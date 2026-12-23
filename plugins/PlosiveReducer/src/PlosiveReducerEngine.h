// Officina Plosive Reducer - DSP engine: linear-phase low band, look-ahead thump detector, gain. GPLv3.
#pragma once

#include <ofx/dsp/Biquad.h>
#include <ofx/dsp/Math.h>

#include <juce_core/juce_core.h>

#include <algorithm>
#include <cmath>
#include <vector>

namespace ofx::plosivereducer
{
/** Fixed constants of the design. */
inline constexpr double kLatencySeconds = 0.030;
inline constexpr double kBoxFactor = 0.443;   ///< box length M = 0.443 fs / frequency
inline constexpr double kGainLeadSeconds = 0.012;  ///< the gain applied to a sample was computed this long after it arrived
inline constexpr double kReferenceDelaySeconds = 0.025; ///< the slow reference level used for the amount lags by this much
inline constexpr double kDetectorRatio = 0.65; ///< corner of the detector low-pass relative to `frequency`: keeps the voice fundamental out
inline constexpr double kProgramSeconds = 3.0;  ///< averaging time of the programme level (only while something is playing)
inline constexpr double kMinFrequency = 60.0; ///< lowest `frequency` (sizes the buffers)
inline constexpr double kMaxFrequency = 300.0;

inline int latencyFor (double fs) noexcept
{
    return (int) std::lround (kLatencySeconds * fs);
}

inline int boxLengthFor (double fs, double frequency) noexcept
{
    return std::max (2, (int) std::lround (kBoxFactor * fs / std::clamp (frequency, kMinFrequency, kMaxFrequency)));
}

/** Linear-phase low-pass from running averages: H = box^2, low = 3 H^2 - 2 H^3 (six boxes in a chain, the H^2 tap is
    delayed by M - 1 samples so that both branches line up). Total delay 3 (M - 1), O(1) per sample, two channels.
    The running sums are recomputed exactly once per M samples, so rounding errors never accumulate. */
class SharpLow
{
public:
    static constexpr int kBoxes = 6;

    void allocate (int maxLength)
    {
        maxM = std::max (2, maxLength);
        for (int c = 0; c < 2; ++c)
        {
            for (int k = 0; k < kBoxes; ++k)
                buf[c][k].assign ((size_t) maxM, 0.0);
            tapRing[c].assign ((size_t) juce::nextPowerOfTwo (maxM + 1), 0.0);
        }
        tapMask = (int) tapRing[0].size() - 1;
        configure (2);
    }

    /** Sets the box length (<= the allocated maximum) and clears the state. */
    void configure (int length) noexcept
    {
        M = std::clamp (length, 2, maxM);
        invM = 1.0 / (double) M;
        clear();
    }

    void clear() noexcept
    {
        for (int c = 0; c < 2; ++c)
        {
            for (int k = 0; k < kBoxes; ++k)
            {
                std::fill (buf[c][k].begin(), buf[c][k].end(), 0.0);
                sum[c][k] = 0.0;
            }
            std::fill (tapRing[c].begin(), tapRing[c].end(), 0.0);
        }
        pos = 0;
        tapPos = 0;
    }

    int length() const noexcept { return M; }
    int delay() const noexcept { return 3 * (M - 1); }

    void process (const double* in, double* out) noexcept
    {
        for (int c = 0; c < 2; ++c)
        {
            double s = in[c], tap = 0.0;
            for (int k = 0; k < kBoxes; ++k)
            {
                double& slot = buf[c][k][(size_t) pos];
                sum[c][k] += s - slot;
                slot = s;
                s = sum[c][k] * invM;
                if (k == 3)
                    tap = s;
            }
            tapRing[c][(size_t) (tapPos & tapMask)] = tap;
            const double d = tapRing[c][(size_t) ((tapPos - (M - 1)) & tapMask)];
            out[c] = 3.0 * d - 2.0 * s;
        }
        ++tapPos;
        if (++pos >= M)
        {
            pos = 0;
            for (int c = 0; c < 2; ++c)
                for (int k = 0; k < kBoxes; ++k)
                {
                    double t = 0.0;
                    const double* b = buf[c][k].data();
                    for (int i = 0; i < M; ++i)
                        t += b[i];
                    sum[c][k] = t;
                }
        }
    }

private:
    std::vector<double> buf[2][kBoxes];
    std::vector<double> tapRing[2];
    double sum[2][kBoxes] = {};
    double invM = 0.5;
    int M = 2, maxM = 2, pos = 0, tapPos = 0, tapMask = 0;
};

struct EngineParams
{
    double sensitivity = 50.0;  ///< 0..100 %, 0 = never triggers
    double reductionDb = 18.0;  ///< 0..30 dB
    double frequency = 150.0;   ///< Hz
    double recoveryMs = 80.0;
};

struct EngineFrame
{
    double xd[2] = { 0.0, 0.0 };  ///< input delayed by the latency
    double low[2] = { 0.0, 0.0 }; ///< low band, aligned with xd
    double gain = 1.0;            ///< linear gain of the low band (1 = untouched)
    double lowLevelDb = -200.0;   ///< detector level of the low band (fast)
    double reductionDb = 0.0;     ///< -20 log10 (gain)
    bool active = false;
};

class Engine
{
public:
    /** Allocates; call outside the audio thread. */
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        lat = latencyFor (fs);
        maxM = boxLengthFor (fs, kMinFrequency) + 1;
        const int needed = lat + 6 * maxM + 64;
        gainDelay = std::max (0, lat - (int) std::lround (kGainLeadSeconds * fs));
        refDelay = std::max (1, (int) std::lround (kReferenceDelaySeconds * fs));
        histSize = juce::nextPowerOfTwo (std::max (gainDelay, refDelay) + 2);
        histMask = histSize - 1;
        lsHist.assign ((size_t) histSize, 0.0);
        gdHist.assign ((size_t) histSize, 0.0);
        const int size = juce::nextPowerOfTwo (needed);
        for (auto& r : ring)
            r.assign ((size_t) size, 0.0);
        mask = size - 1;
        for (auto& f : filt)
            f.allocate (maxM);

        cFast = std::exp (-1.0 / (0.004 * fs));
        cSlowUp = std::exp (-1.0 / (0.200 * fs));
        cSlowDown = std::exp (-1.0 / (0.100 * fs));
        cAttack = std::exp (-1.0 / (0.003 * fs));
        cDetFreq = 1.0 - std::exp (-16.0 / (0.020 * fs));
        fadeStep = 1.0 / (0.030 * fs);
        setParams (params);
        reset();
    }

    int latency() const noexcept { return lat; }

    void setParams (const EngineParams& p) noexcept
    {
        params = p;
        params.frequency = std::clamp (p.frequency, kMinFrequency, kMaxFrequency);
        targetM = boxLengthFor (fs, params.frequency);
        cRelease = std::exp (-1.0 / (std::max (1.0, p.recoveryMs) * 0.001 * fs));
        const double nyq = 0.45 * fs;
        bandTop = std::min (5000.0, nyq);
    }

    void reset() noexcept
    {
        for (auto& r : ring)
            std::fill (r.begin(), r.end(), 0.0);
        wp = 0;
        cur = 0;
        fading = false;
        w = 0.0;
        filt[0].configure (targetM);
        filt[1].configure (targetM);
        detFreq = params.frequency;
        detCoefFreq = -1.0;
        ctrl = 0;
        updateDetectorCoefs();
        for (int c = 0; c < 2; ++c)
        {
            lp[c].reset();
            lp2[c].reset();
            hp[c].reset();
            top[c].reset();
        }
        lf = ls = hf = hs = 0.0;
        fastTotal = program = programAge = heldHigh = 0.0;
        holdCount = 0;
        gdB = 0.0;
        active = false;
        std::fill (lsHist.begin(), lsHist.end(), 0.0);
        std::fill (gdHist.begin(), gdHist.end(), 0.0);
        tick = 0;
    }

    /** False when an internal value left the finite range (the caller then resets). */
    bool healthy() const noexcept
    {
        return std::isfinite (lf) && std::isfinite (ls) && std::isfinite (hf) && std::isfinite (hs)
               && std::isfinite (program) && std::isfinite (fastTotal) && std::isfinite (gdB) && std::isfinite (w);
    }

    /** One stereo sample. Inputs must be finite and of sane size. */
    void process (double xl, double xr, EngineFrame& out) noexcept
    {
        const double x[2] = { xl, xr };
        for (int c = 0; c < 2; ++c)
            ring[c][(size_t) (wp & mask)] = x[c];
        wp = (wp + 1) & mask;

        // ------------------------------------------------------------ detector (on the undelayed input)
        double pl = 0.0, ph = 0.0;
        for (int c = 0; c < 2; ++c)
        {
            const double yl = lp2[c].process (lp[c].process (x[c]));
            const double yh = top[c].process (hp[c].process (x[c]));
            pl = std::max (pl, yl * yl);
            ph = std::max (ph, yh * yh);
        }
        lf = cFast * lf + (1.0 - cFast) * pl;
        hf = cFast * hf + (1.0 - cFast) * ph;
        const double pt = std::max (xl * xl, xr * xr);
        fastTotal = tiny (cFast * fastTotal + (1.0 - cFast) * pt);
        if (fastTotal > kProgramGate) // the programme level holds during pauses; it starts quickly, then averages slowly
        {
            programAge = std::min (programAge + 1.0, kProgramSeconds * fs);
            program += (pt - program) / std::max (programAge, 0.05 * fs);
        }
        slowUpdate (ls, pl);
        slowUpdate (hs, ph);
        lf = tiny (lf);
        hf = tiny (hf);
        ls = tiny (ls);
        hs = tiny (hs);

        if ((++ctrl & 15) == 0)
        {
            detFreq += (params.frequency - detFreq) * cDetFreq;
            if (std::abs (detFreq - params.frequency) < 1.0e-3 * params.frequency)
                detFreq = params.frequency;
            if (detFreq != detCoefFreq)
                updateDetectorCoefs();
        }

        const double lfDb = dsp::powerToDb (lf), lsDb = dsp::powerToDb (ls);
        const double hfDb = dsp::powerToDb (hf), hsDb = dsp::powerToDb (hs);
        const double rise = lfDb - std::max (lsDb, -60.0);
        // the click of a drum is over before the low band has risen: its high-band rise is remembered for a while
        const double riseHighNow = hfDb - std::max (hsDb, -70.0);
        if (riseHighNow >= heldHigh)
        {
            heldHigh = riseHighNow;
            holdCount = (int) (0.025 * fs);
        }
        else if (holdCount > 0)
            --holdCount;
        else
            heldHigh = std::max (riseHighNow, heldHigh - 1000.0 / fs); // 1 dB per ms
        const double riseHigh = heldHigh;

        if (params.sensitivity <= 0.0)
            active = false;
        else if (! active)
        {
            const double threshold = 24.0 - 0.18 * params.sensitivity;
            // a thump is also loud compared with the voice itself (a soft "m" after a pause is not)
            const double loudEnough = dsp::powerToDb (program) + 6.0 - 0.18 * params.sensitivity;
            active = lfDb > -45.0 && lfDb > loudEnough && rise > threshold && rise - riseHigh > 6.0 && lfDb - hfDb > 3.0;
        }
        else if (rise < 3.0)
            active = false;

        // The amount is measured against the slow level as it was 25 ms ago, so that the thump itself has not yet lifted it.
        lsHist[(size_t) (tick & histMask)] = ls;
        const double lsRefDb = dsp::powerToDb (lsHist[(size_t) ((tick - refDelay) & histMask)]);
        const double amount = lfDb - std::max (lsRefDb, -60.0);

        const double wanted = active ? std::clamp (std::min (params.reductionDb, amount), 0.0, 60.0) : 0.0;
        const double target = -wanted;
        if (target < gdB)
            gdB = target + (gdB - target) * cAttack;
        else if (gdB < target)
            gdB = target + (gdB - target) * cRelease;
        if (wanted == 0.0 && gdB > -0.01)
            gdB = 0.0;
        // The gain computed now is used `gainDelay` samples later, on the sample that arrived 30 ms ago: look-ahead.
        gdHist[(size_t) (tick & histMask)] = gdB;
        const double gdApplied = gdHist[(size_t) ((tick - gainDelay) & histMask)];
        tick = (tick + 1) & histMask;
        const double g = gdApplied == 0.0 ? 1.0 : std::pow (10.0, gdApplied * 0.05);

        // ------------------------------------------------------------ low band (aligned with the delayed input)
        double lowA[2], lowB[2], v[2];
        feed (filt[cur], v, lowA);
        if (fading)
        {
            feed (filt[1 - cur], v, lowB);
            for (int c = 0; c < 2; ++c)
                out.low[c] = lowA[c] + w * (lowB[c] - lowA[c]);
            w += fadeStep;
            if (w >= 1.0)
            {
                cur = 1 - cur;
                fading = false;
                w = 0.0;
            }
        }
        else
        {
            out.low[0] = lowA[0];
            out.low[1] = lowA[1];
        }
        for (int c = 0; c < 2; ++c)
            out.xd[c] = ring[c][(size_t) ((wp - 1 - lat) & mask)];
        out.gain = g;
        out.lowLevelDb = lfDb;
        out.reductionDb = -gdApplied;
        out.active = active;

        // ------------------------------------------------------------ a different frequency: prime a second filter
        if (! fading && targetM != filt[cur].length())
            startFade();
    }

private:
    static double tiny (double v) noexcept { return v < 1.0e-30 ? 0.0 : v; }

    void slowUpdate (double& env, double p) const noexcept
    {
        env = (p > env ? cSlowUp : cSlowDown) * env + (p > env ? 1.0 - cSlowUp : 1.0 - cSlowDown) * p;
    }

    /** Reads the filter input (the signal delayed so that the output lines up with xd) and runs the filter. */
    void feed (SharpLow& f, double* v, double* low) noexcept
    {
        const int d = lat - f.delay();
        for (int c = 0; c < 2; ++c)
            v[c] = ring[c][(size_t) ((wp - 1 - d) & mask)];
        f.process (v, low);
    }

    void startFade() noexcept
    {
        SharpLow& f = filt[1 - cur];
        f.configure (targetM);
        const int d = lat - f.delay();
        const int n = 6 * targetM + 2;
        double v[2], tmp[2];
        for (int j = n - 1; j >= 0; --j)
        {
            for (int c = 0; c < 2; ++c)
                v[c] = ring[c][(size_t) ((wp - 1 - d - j) & mask)];
            f.process (v, tmp);
        }
        fading = true;
        w = 0.0;
    }

    void updateDetectorCoefs() noexcept
    {
        constexpr double q = 0.7071067811865476;
        // 4th-order Butterworth
        const auto cl = dsp::makeBiquadCoeffs (dsp::BiquadType::LowPass, fs, kDetectorRatio * detFreq, 0.5411961001461970);
        const auto cl2 = dsp::makeBiquadCoeffs (dsp::BiquadType::LowPass, fs, kDetectorRatio * detFreq, 1.3065629648763766);
        const auto ch = dsp::makeBiquadCoeffs (dsp::BiquadType::HighPass, fs, 2.5 * detFreq, q);
        const auto ct = dsp::makeBiquadCoeffs (dsp::BiquadType::LowPass, fs, bandTop, q);
        for (int c = 0; c < 2; ++c)
        {
            lp[c].setCoeffs (cl);
            lp2[c].setCoeffs (cl2);
            hp[c].setCoeffs (ch);
            top[c].setCoeffs (ct);
        }
        detCoefFreq = detFreq;
    }

    EngineParams params;
    double fs = 44100.0;
    int lat = 0, maxM = 2, mask = 0, wp = 0, targetM = 2;
    int gainDelay = 0, refDelay = 1, histSize = 1, histMask = 0, tick = 0;
    std::vector<double> lsHist, gdHist;
    std::vector<double> ring[2];

    SharpLow filt[2];
    int cur = 0;
    bool fading = false;
    double w = 0.0, fadeStep = 0.01;

    dsp::Biquad lp[2], lp2[2], hp[2], top[2];
    double detFreq = 150.0, detCoefFreq = -1.0, bandTop = 5000.0;
    int ctrl = 0;
    double lf = 0.0, ls = 0.0, hf = 0.0, hs = 0.0;
    double cFast = 0.0, cSlowUp = 0.0, cSlowDown = 0.0, cAttack = 0.0, cRelease = 0.0, cDetFreq = 0.1;
    static constexpr double kProgramGate = 1.0e-5; ///< -50 dB of power
    double fastTotal = 0.0, program = 0.0, programAge = 0.0, heldHigh = 0.0;
    int holdCount = 0;
    double gdB = 0.0;
    bool active = false;
};
} // namespace ofx::plosivereducer
