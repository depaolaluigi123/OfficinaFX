// Officina Breath Reducer - frame classifier (RMS, zero-crossing rate, autocorrelation voicing), smoothed gain and
// learned room tone. One instance for both channels (the gain is linked). GPLv3.
#pragma once

#include <ofx/dsp/Math.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace ofx::breathreducer
{
struct EngineParams
{
    float energyDb = -35.0f;     // frames at or above this level are voice
    float breathThr = 0.5f;      // 0..1: breath likelihood required (higher = stricter)
    float reductionDb = -12.0f;  // <= 0
    float fadeInMs = 10.0f, fadeOutMs = 30.0f;
    float roomDb = -80.0f;       // <= -79.5: off
    int monitor = 0;
};

class Engine
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        latency = (int) std::lround (0.02 * fs);
        win = (int) std::lround (0.025 * fs);
        hop = std::max (8, (int) std::lround (0.005 * fs));
        ringSize = 1;
        while (ringSize < std::max (latency, win) + 8)
            ringSize <<= 1;
        mask = ringSize - 1;
        dl.assign ((size_t) ringSize, 0.0f);
        dr.assign ((size_t) ringSize, 0.0f);
        mono.assign ((size_t) ringSize, 0.0f);
        dec = std::max (1, (int) std::lround (fs / 8000.0));
        decBuf.assign ((size_t) (win / dec + 2), 0.0);
        prefix.assign (decBuf.size() + 1, 0.0);
        aLow = 1.0 - std::exp (-2.0 * dsp::kPi * 500.0 / fs);
        nlNorm = 1.0 / std::sqrt ((1.0 / 3.0) * aLow / (2.0 - aLow));
        nhNorm = 1.0 / std::sqrt ((1.0 / 3.0) * (1.0 + aLow / (2.0 - aLow) - 2.0 * aLow));
        aPow = 1.0 - std::exp (-1.0 / (0.02 * fs));
        reset();
    }

    int getLatency() const noexcept { return latency; }

    void reset() noexcept
    {
        std::fill (dl.begin(), dl.end(), 0.0f);
        std::fill (dr.begin(), dr.end(), 0.0f);
        std::fill (mono.begin(), mono.end(), 0.0f);
        n = 0;
        sinceHop = 0;
        gDb = 0.0;
        targetDb = 0.0;
        breathFrames = 0;
        lowState = 0.0;
        powLow = powHigh = 0.0;
        floorLow = floorHigh = -1.0;
        nlStateL = nlStateR = 0.0;
        rngL = 0x12345678u;
        rngR = 0x9e3779b9u;
        lastLevelDb = -120.0;
    }

    double getGainDb() const noexcept { return gDb; }

    /** Processes one stereo sample pair in place. */
    void process (float& l, float& r, bool mono2, const EngineParams& P) noexcept
    {
        float xl = std::isfinite (l) ? l : 0.0f, xr = std::isfinite (r) ? r : 0.0f;
        if (mono2)
            xl = xr = 0.5f * (xl + xr);
        const size_t w = (size_t) (n & mask);
        dl[w] = xl;
        dr[w] = xr;
        const double m = 0.5 * ((double) xl + (double) xr);
        mono[w] = (float) m;

        // Band powers for the room-tone learning.
        lowState += aLow * (m - lowState);
        const double hi = m - lowState;
        powLow += aPow * (lowState * lowState - powLow);
        powHigh += aPow * (hi * hi - powHigh);

        if (++sinceHop >= hop)
        {
            sinceHop = 0;
            analyse (P);
        }

        // Gain smoothing in dB: fade-in towards a deeper reduction, fade-out back to unity.
        const double tau = (targetDb < gDb ? (double) P.fadeInMs : (double) P.fadeOutMs) * 0.001 / 2.2;
        const double a = 1.0 - std::exp (-1.0 / std::max (1.0e-4, tau * fs));
        gDb += a * (targetDb - gDb);

        const size_t o = (size_t) ((n - latency) & mask);
        const double g = std::pow (10.0, gDb / 20.0);
        double ol = (double) dl[o], orr = (double) dr[o];
        if (P.monitor == 0)
        {
            const double roomGain = P.roomDb > -79.5f ? std::pow (10.0, (double) P.roomDb / 20.0) : 0.0;
            double fillL = 0.0, fillR = 0.0;
            if (roomGain > 0.0 && floorLow >= 0.0 && g < 0.999)
            {
                const double fill = (1.0 - g) * roomGain;
                fillL = fill * room (rngL, nlStateL);
                fillR = mono2 ? fillL : fill * room (rngR, nlStateR);
            }
            ol = ol * g + fillL;
            orr = orr * g + fillR;
        }
        else
        {
            const double red = (double) P.reductionDb;
            double b = red < -0.01 ? std::clamp (gDb / red, 0.0, 1.0) : 0.0;
            if (P.monitor == 2)
                b = 1.0 - b;
            ol *= b;
            orr *= b;
        }
        l = (float) ol;
        r = (float) orr;
        ++n;
    }

private:
    double room (uint32_t& rng, double& nl) noexcept
    {
        rng ^= rng << 13;
        rng ^= rng >> 17;
        rng ^= rng << 5;
        const double wn = ((double) rng / 4294967296.0) * 2.0 - 1.0;
        nl += aLow * (wn - nl);
        // Low band: one-pole low-pass of the noise; high band: its complement. Both normalised to unit rms.
        return nl * nlNorm * floorLow + (wn - nl) * nhNorm * floorHigh;
    }

    void analyse (const EngineParams& P) noexcept
    {
        // Frame: the last `win` samples of the mono sum.
        double e = 0.0;
        int zc = 0;
        float prev = mono[(size_t) ((n - win + 1) & mask)];
        for (int k = 0; k < win; ++k)
        {
            const float v = mono[(size_t) ((n - win + 1 + k) & mask)];
            e += (double) v * v;
            if ((v >= 0.0f) != (prev >= 0.0f))
                ++zc;
            prev = v;
        }
        const double rms = std::sqrt (e / win);
        const double rmsDb = rms > 1.0e-9 ? 20.0 * std::log10 (rms) : -180.0;
        const double zr = zc / (win / fs); // crossings per second

        // Voicing: normalised autocorrelation peak on a decimated copy (~8 kHz), lags 2.5-12.5 ms.
        const int nd = win / dec;
        double mean = 0.0;
        for (int k = 0; k < nd; ++k)
        {
            double s = 0.0;
            for (int j = 0; j < dec; ++j)
                s += mono[(size_t) ((n - win + 1 + k * dec + j) & mask)];
            decBuf[(size_t) k] = s / dec;
            mean += decBuf[(size_t) k];
        }
        mean /= std::max (1, nd);
        prefix[0] = 0.0;
        for (int k = 0; k < nd; ++k)
        {
            decBuf[(size_t) k] -= mean;
            prefix[(size_t) k + 1] = prefix[(size_t) k] + decBuf[(size_t) k] * decBuf[(size_t) k];
        }
        double v = 0.0;
        const double fd = fs / dec;
        const int lo = std::max (2, (int) (fd * 0.0025)), hi = std::min (nd - 8, (int) (fd * 0.0125));
        for (int l = lo; l <= hi; ++l)
        {
            double s = 0.0;
            for (int k = 0; k + l < nd; ++k)
                s += decBuf[(size_t) k] * decBuf[(size_t) (k + l)];
            const double e1 = prefix[(size_t) (nd - l)], e2 = prefix[(size_t) nd] - prefix[(size_t) l];
            const double den = std::sqrt (e1 * e2);
            if (den > 1.0e-18)
                v = std::max (v, s / den);
        }

        // Room tone floors: slowly rising minimum of the band powers.
        const double pl = std::sqrt (std::max (0.0, powLow)), ph = std::sqrt (std::max (0.0, powHigh));
        const double rise = std::pow (1.0 + 0.05, (double) hop / fs); // about 5 % per second
        if (floorLow < 0.0)
        {
            floorLow = pl;
            floorHigh = ph;
        }
        else
        {
            floorLow = std::min (pl, floorLow * rise);
            floorHigh = std::min (ph, floorHigh * rise);
        }

        // Classification.
        const bool silent = rmsDb < -80.0;
        const bool loud = rmsDb >= (double) P.energyDb;
        const double periodic = 1.0 - std::clamp (v / 0.6, 0.0, 1.0); // 1 for noise, 0 for periodic frames
        const double noisy = std::clamp (zr / 3000.0, 0.0, 1.0);
        const double score = 0.6 * periodic + 0.4 * noisy;
        const double need = 0.3 + 0.6 * (double) P.breathThr;
        const bool breath = ! silent && ! loud && v < 0.55 && score >= need;
        breathFrames = breath ? std::min (breathFrames + 1, 1000) : 0;
        targetDb = breathFrames >= 2 ? (double) P.reductionDb : 0.0;
        lastLevelDb = rmsDb;
    }

    double fs = 44100.0, aLow = 0.0, nlNorm = 1.0, nhNorm = 1.0, aPow = 0.0, gDb = 0.0, targetDb = 0.0,
           lowState = 0.0, powLow = 0.0, powHigh = 0.0, floorLow = -1.0, floorHigh = -1.0, nlStateL = 0.0,
           nlStateR = 0.0, lastLevelDb = -120.0;
    int latency = 0, win = 1, hop = 1, ringSize = 1, dec = 1, sinceHop = 0, breathFrames = 0;
    long long n = 0, mask = 0;
    uint32_t rngL = 1, rngR = 2;
    std::vector<float> dl, dr, mono;
    std::vector<double> decBuf, prefix;
};
} // namespace ofx::breathreducer
