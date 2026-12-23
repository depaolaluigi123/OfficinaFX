// OfficinaFX - N-band crossovers (2-6 bands): Linkwitz-Riley 24 dB/oct and linear-phase FIR. GPLv3.
#pragma once

#include <ofx/dsp/Biquad.h>
#include <ofx/dsp/Fft.h>
#include <ofx/dsp/PartitionedConvolver.h>

#include <array>
#include <memory>
#include <vector>

namespace ofx::dsp
{
/** Linkwitz-Riley 4th order (two cascaded Butterworth sections per slope) crossover, one channel.
    Band k is split off the "high" branch of split k. Every band that is produced before a later
    split is also passed through the allpass equivalent of that later split, so that the sum of all
    bands is an allpass of the input (flat magnitude) instead of having dips.

        auto xo = Crossover(); xo.prepare (fs, 3); xo.setFrequency (0, 200); xo.setFrequency (1, 3000);
        double bands[Crossover::kMaxBands]; xo.process (x, bands);   // bands[0..2] */
class Crossover
{
public:
    static constexpr int kMaxBands = 6;

    void prepare (double sampleRate, int numBandsIn)
    {
        fs = sampleRate;
        numBands = std::clamp (numBandsIn, 2, kMaxBands);
        for (int i = 0; i < numBands - 1; ++i)
            setFrequency (i, defaultFreq (i));
        reset();
    }

    int getNumBands() const noexcept { return numBands; }

    /** Split frequency `index` (0 .. numBands-2) in Hz. Keep them increasing. */
    void setFrequency (int index, double hz)
    {
        hz = std::clamp (hz, 10.0, 0.45 * fs);
        freq[(size_t) index] = hz;
        const auto lp = makeBiquadCoeffs (BiquadType::LowPass, fs, hz, kButterworthQ);
        const auto hp = makeBiquadCoeffs (BiquadType::HighPass, fs, hz, kButterworthQ);
        split[(size_t) index].lp[0].setCoeffs (lp);
        split[(size_t) index].lp[1].setCoeffs (lp);
        split[(size_t) index].hp[0].setCoeffs (hp);
        split[(size_t) index].hp[1].setCoeffs (hp);
        const auto ap = makeAllpass (hz);
        for (int band = 0; band < index; ++band)
            comp[(size_t) band][(size_t) index].setCoeffs (ap);
    }

    double getFrequency (int index) const noexcept { return freq[(size_t) index]; }

    void reset() noexcept
    {
        for (auto& s : split)
            for (int i = 0; i < 2; ++i)
            {
                s.lp[i].reset();
                s.hp[i].reset();
            }
        for (auto& row : comp)
            for (auto& b : row)
                b.reset();
    }

    /** Splits one sample into numBands outputs (out must hold at least numBands values). */
    void process (double x, double* out) noexcept
    {
        double rest = x;
        for (int i = 0; i < numBands - 1; ++i)
        {
            auto& s = split[(size_t) i];
            double low = s.lp[1].process (s.lp[0].process (rest));
            rest = s.hp[1].process (s.hp[0].process (rest));
            // allpass compensation for all later splits
            for (int j = i + 1; j < numBands - 1; ++j)
                low = comp[(size_t) i][(size_t) j].process (low);
            out[i] = low;
        }
        out[numBands - 1] = rest;
    }

private:
    static constexpr double kButterworthQ = 0.70710678118654752;

    BiquadCoeffs makeAllpass (double hz) const noexcept
    {
        // RBJ allpass with Q = 1/sqrt(2): the sum of the two LR4 branches has exactly this response.
        const double w0 = kTwoPi * hz / fs;
        const double alpha = std::sin (w0) / (2.0 * kButterworthQ);
        const double a0 = 1.0 + alpha;
        BiquadCoeffs c;
        c.b0 = (1.0 - alpha) / a0;
        c.b1 = -2.0 * std::cos (w0) / a0;
        c.b2 = (1.0 + alpha) / a0;
        c.a1 = c.b1;
        c.a2 = (1.0 - alpha) / a0;
        return c;
    }

    double defaultFreq (int i) const noexcept
    {
        static constexpr double f[] = { 120.0, 500.0, 2000.0, 6000.0, 12000.0 };
        return std::min (f[i], 0.45 * fs);
    }

    struct Split
    {
        Biquad lp[2], hp[2];
    };

    double fs = 44100.0;
    int numBands = 2;
    std::array<double, kMaxBands> freq {};
    std::array<Split, kMaxBands - 1> split;
    std::array<std::array<Biquad, kMaxBands - 1>, kMaxBands - 1> comp;
};

/** Linear-phase crossover: band 0 is a windowed-sinc low-pass, band k is the difference of two
    neighbouring low-pass kernels and the last band is "delta - lowpass", so the bands add up to a
    pure delay of latency() samples (no magnitude or phase error at all). Uses FFT convolution.
    Kernels can be redesigned at run time from any non-audio thread (see PartitionedConvolver). */
class LinearPhaseCrossover
{
public:
    static constexpr int kMaxBands = 6;

    /** numTaps must be odd. Latency = (numTaps - 1) / 2 + partition. */
    void prepare (double sampleRate, int numChannels, int numBandsIn, int numTaps = 2047, int partition = 512)
    {
        fs = sampleRate;
        taps = numTaps | 1;
        numBands = std::clamp (numBandsIn, 2, kMaxBands);
        channels = numChannels;
        convolvers.clear();
        for (int i = 0; i < channels * numBands; ++i)
        {
            convolvers.push_back (std::make_unique<PartitionedConvolver>());
            convolvers.back()->prepare (partition, taps);
        }
        latency = (taps - 1) / 2 + partition;
        for (int i = 0; i < numBands - 1; ++i)
            freq[(size_t) i] = 100.0 * std::pow (2.0, 2.0 * i + 1.0);
        redesign (true);
    }

    int getNumBands() const noexcept { return numBands; }
    int getLatencySamples() const noexcept { return latency; }

    void reset() noexcept
    {
        for (auto& c : convolvers)
            c->reset();
    }

    /** Non-audio thread. Returns false if the previous design has not been picked up yet. */
    bool setFrequencies (const std::vector<double>& hz)
    {
        for (size_t i = 0; i < hz.size() && i < (size_t) numBands - 1; ++i)
            freq[i] = hz[i];
        return redesign();
    }

    /** in: numChannels input channels; out[ch * numBands + band]: output pointers (may not alias `in`). */
    void process (const float* const* in, float* const* out, int numSamples) noexcept
    {
        for (int ch = 0; ch < channels; ++ch)
            for (int b = 0; b < numBands; ++b)
                convolvers[(size_t) (ch * numBands + b)]->process (in[ch], out[ch * numBands + b], numSamples);
    }

private:
    bool redesign (bool immediate = false)
    {
        for (auto& c : convolvers)
            if (! immediate && ! c->isIdle())
                return false;

        const int centre = (taps - 1) / 2;
        std::vector<std::vector<double>> lowpass ((size_t) numBands - 1, std::vector<double> ((size_t) taps));
        for (int s = 0; s < numBands - 1; ++s)
        {
            const double fc = std::clamp (freq[(size_t) s], 10.0, 0.49 * fs) / fs; // cycles per sample
            double sum = 0.0;
            for (int i = 0; i < taps; ++i)
            {
                const double x = i - centre;
                const double sinc = x == 0.0 ? 2.0 * fc : std::sin (kTwoPi * fc * x) / (kPi * x);
                lowpass[(size_t) s][(size_t) i] = sinc * blackmanHarris (i, taps);
                sum += lowpass[(size_t) s][(size_t) i];
            }
            for (auto& v : lowpass[(size_t) s])
                v /= sum; // exact unity gain at DC
        }

        std::vector<double> k ((size_t) taps);
        for (int b = 0; b < numBands; ++b)
        {
            for (int i = 0; i < taps; ++i)
            {
                const double hi = b < numBands - 1 ? lowpass[(size_t) b][(size_t) i] : (i == centre ? 1.0 : 0.0);
                const double lo = b > 0 ? lowpass[(size_t) b - 1][(size_t) i] : 0.0;
                k[(size_t) i] = hi - lo;
            }
            for (int ch = 0; ch < channels; ++ch)
            {
                auto& c = *convolvers[(size_t) (ch * numBands + b)];
                if (immediate)
                    c.setKernelImmediate (k.data(), taps);
                else
                    c.submitKernel (k.data(), taps);
            }
        }
        return true;
    }

    double fs = 44100.0;
    int taps = 2047, numBands = 2, channels = 2, latency = 0;
    std::array<double, kMaxBands> freq {};
    std::vector<std::unique_ptr<PartitionedConvolver>> convolvers;
};
} // namespace ofx::dsp
