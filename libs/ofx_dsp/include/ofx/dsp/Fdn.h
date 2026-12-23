// OfficinaFX - feedback delay network (8 or 16 lines): the core of an algorithmic reverb. GPLv3.
#pragma once

#include <ofx/dsp/Biquad.h>
#include <ofx/dsp/FractionalDelay.h>
#include <ofx/dsp/Math.h>

#include <array>
#include <vector>

namespace ofx::dsp
{
/** Feedback delay network with an orthogonal (energy preserving) mixing matrix, per-line
    frequency dependent decay (low shelf + high shelf around a mid band with its own RT60), slow
    delay modulation (Hermite interpolation) and a freeze mode.

        Fdn fdn; fdn.prepare (fs, 16);
        fdn.setSize (1.0); fdn.setDecay (2.5, 2.0, 0.8);   // RT60 low / mid / high in seconds
        fdn.process (inL, inR, outL, outR);                 // feed it a dry/diffused signal

    Per line, the gain over one pass of D samples is 10^(-3 D / (fs RT60)) in each band, so the
    reverberation time of every band matches its setting. No allocation after prepare(). */
class Fdn
{
public:
    enum class Mixing { Hadamard, Householder };
    static constexpr int kMaxLines = 16;

    /** numLines: 8 or 16. maxSize is the largest value later given to setSize(). */
    void prepare (double sampleRate, int numLinesIn = 16, double maxSize = 2.0)
    {
        fs = sampleRate;
        n = numLinesIn >= 16 ? 16 : 8;
        maxScale = maxSize;
        for (int i = 0; i < n; ++i)
        {
            const double base = baseSeconds (i);
            lines[(size_t) i].delay.prepare ((int) std::ceil (base * fs * maxScale * 1.05) + 64);
        }
        modPhase.fill (0.0);
        setSize (1.0);
        setCrossovers (250.0, 4000.0);
        setDecay (2.0, 2.0, 2.0);
        setModulation (2.0, 0.3);
        reset();
    }

    void reset() noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            lines[(size_t) i].delay.reset();
            lines[(size_t) i].low.reset();
            lines[(size_t) i].high.reset();
        }
    }

    /** Scales the delay lengths: 0.25 .. maxSize (1 = 21..71 ms). */
    void setSize (double scale)
    {
        scale = std::clamp (scale, 0.1, maxScale);
        for (int i = 0; i < n; ++i)
            lines[(size_t) i].length = (double) nextPrime ((int) std::lround (baseSeconds (i) * fs * scale));
        updateFilters();
    }

    /** RT60 in seconds for the low band, the mid band and the high band. */
    void setDecay (double low, double mid, double high)
    {
        rt60Low = std::max (0.05, low);
        rt60Mid = std::max (0.05, mid);
        rt60High = std::max (0.05, high);
        updateFilters();
    }

    void setCrossovers (double lowHz, double highHz)
    {
        xoLow = lowHz;
        xoHigh = highHz;
        updateFilters();
    }

    void setMixing (Mixing m) noexcept { mixing = m; }

    /** depth in samples (peak), rate in Hz. Depth 0 disables the modulation. */
    void setModulation (double depthSamples, double rateHz) noexcept
    {
        modDepth = std::max (0.0, depthSamples);
        modInc = kTwoPi * rateHz / fs;
    }

    /** Freeze: the input is muted and the loop gain becomes (almost) 1, so the tail is held. */
    void setFreeze (bool on) noexcept { frozen = on; }

    void process (double inL, double inR, double& outL, double& outR) noexcept
    {
        std::array<double, kMaxLines> y {};
        double l = 0.0, r = 0.0;
        for (int i = 0; i < n; ++i)
        {
            auto& line = lines[(size_t) i];
            modPhase[(size_t) i] += modInc * (1.0 + 0.07 * i);
            if (modPhase[(size_t) i] > kTwoPi)
                modPhase[(size_t) i] -= kTwoPi;
            const double d = line.length + modDepth * std::sin (modPhase[(size_t) i] + 0.9 * i);
            double v = line.delay.read (d);
            if (! frozen)
            {
                v = line.low.process (v);
                v = line.high.process (v);
                v *= line.gain;
            }
            else
            {
                v *= kFreezeGain;
            }
            y[(size_t) i] = v;
            l += v * (i & 1 ? 1.0 : -1.0);
            r += v * ((i >> 1) & 1 ? 1.0 : -1.0);
        }

        mix (y);

        const double scale = frozen ? 0.0 : inputGain;
        for (int i = 0; i < n; ++i)
        {
            const double in = scale * (inL * (i & 1 ? 1.0 : -1.0) + inR * ((i >> 1) & 1 ? 1.0 : -1.0));
            auto& line = lines[(size_t) i];
            line.delay.write (y[(size_t) i] + in);
            line.delay.advance();
        }
        const double outScale = 1.0 / std::sqrt ((double) n);
        outL = l * outScale;
        outR = r * outScale;
    }

private:
    static constexpr double kFreezeGain = 0.99998;

    struct Line
    {
        FractionalDelay delay;
        Biquad low, high;
        double length = 100.0, gain = 1.0;
    };

    double baseSeconds (int i) const noexcept
    {
        return 0.021 * std::pow (71.0 / 21.0, (double) i / (double) (n - 1));
    }

    static int nextPrime (int v) noexcept
    {
        v = std::max (v, 3) | 1;
        for (;; v += 2)
        {
            bool prime = true;
            for (int d = 3; d * d <= v; d += 2)
                if (v % d == 0)
                {
                    prime = false;
                    break;
                }
            if (prime)
                return v;
        }
    }

    void updateFilters() noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            auto& line = lines[(size_t) i];
            auto gainDbFor = [&] (double rt60) { return -60.0 * line.length / (fs * rt60); };
            const double mid = gainDbFor (rt60Mid);
            line.gain = dbToGain (mid);
            line.low.setCoeffs (makeBiquadCoeffs (BiquadType::LowShelf, fs, xoLow, 0.7071, gainDbFor (rt60Low) - mid));
            line.high.setCoeffs (makeBiquadCoeffs (BiquadType::HighShelf, fs, xoHigh, 0.7071, gainDbFor (rt60High) - mid));
        }
    }

    void mix (std::array<double, kMaxLines>& v) const noexcept
    {
        if (mixing == Mixing::Householder)
        {
            double sum = 0.0;
            for (int i = 0; i < n; ++i)
                sum += v[(size_t) i];
            const double s = 2.0 / n * sum;
            for (int i = 0; i < n; ++i)
                v[(size_t) i] -= s;
            return;
        }
        // fast Walsh-Hadamard transform, normalised to be orthogonal
        for (int len = 1; len < n; len <<= 1)
            for (int i = 0; i < n; i += len << 1)
                for (int j = i; j < i + len; ++j)
                {
                    const double a = v[(size_t) j], b = v[(size_t) (j + len)];
                    v[(size_t) j] = a + b;
                    v[(size_t) (j + len)] = a - b;
                }
        const double norm = 1.0 / std::sqrt ((double) n);
        for (int i = 0; i < n; ++i)
            v[(size_t) i] *= norm;
    }

    double fs = 44100.0, maxScale = 2.0;
    double rt60Low = 2.0, rt60Mid = 2.0, rt60High = 2.0, xoLow = 250.0, xoHigh = 4000.0;
    double modDepth = 0.0, modInc = 0.0;
    double inputGain = 0.35;
    int n = 16;
    bool frozen = false;
    Mixing mixing = Mixing::Hadamard;
    std::array<Line, kMaxLines> lines;
    std::array<double, kMaxLines> modPhase {};
};
} // namespace ofx::dsp
