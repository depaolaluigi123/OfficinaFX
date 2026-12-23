// OfficinaFX - topology-preserving (TPT / trapezoidal) state-variable filter. GPLv3.
#pragma once

#include <ofx/dsp/Math.h>

namespace ofx::dsp
{
/** Zero-delay-feedback state-variable filter (trapezoidal integration of the analogue prototype).
    Stable for any cutoff below Nyquist, also when the parameters are modulated at audio rate.
    Modes: LowPass, HighPass, BandPass (0 dB at the centre), Notch, Peak (LP - HP), AllPass,
    Bell, LowShelf, HighShelf (the last three use gainDb). */
class SvfFilter
{
public:
    enum class Mode { LowPass, HighPass, BandPass, Notch, Peak, AllPass, Bell, LowShelf, HighShelf };

    void prepare (double sampleRate) noexcept
    {
        fs = sampleRate;
        update();
        reset();
    }

    void reset() noexcept { ic1 = ic2 = 0.0; }

    void setMode (Mode m) noexcept { mode = m; update(); }

    /** frequency in Hz, q > 0 (0.707 = Butterworth), gainDb for bell/shelf modes. */
    void set (Mode m, double frequency, double q, double gainDb = 0.0) noexcept
    {
        mode = m;
        freq = frequency;
        qValue = q;
        gain = gainDb;
        update();
    }

    void setFrequency (double hz) noexcept { freq = hz; update(); }
    void setQ (double q) noexcept { qValue = q; update(); }
    void setGainDb (double db) noexcept { gain = db; update(); }

    double process (double v0) noexcept
    {
        const double v3 = v0 - ic2;
        const double v1 = a1 * ic1 + a2 * v3;
        const double v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0 * v1 - ic1;
        ic2 = 2.0 * v2 - ic2;
        return m0 * v0 + m1 * v1 + m2 * v2;
    }

private:
    void update() noexcept
    {
        const double f = std::clamp (freq, 1.0, 0.49 * fs);
        const double q = std::max (qValue, 0.02);
        const double A = std::pow (10.0, gain / 40.0);
        double g = std::tan (kPi * f / fs);
        double k = 1.0 / q;
        switch (mode)
        {
            case Mode::LowPass: m0 = 0.0; m1 = 0.0; m2 = 1.0; break;
            case Mode::BandPass: m0 = 0.0; m1 = k; m2 = 0.0; break; // 0 dB at the centre
            case Mode::HighPass: m0 = 1.0; m1 = -k; m2 = -1.0; break;
            case Mode::Notch: m0 = 1.0; m1 = -k; m2 = 0.0; break;
            case Mode::Peak: m0 = -1.0; m1 = k; m2 = 2.0; break; // low-pass minus high-pass
            case Mode::AllPass: m0 = 1.0; m1 = -2.0 * k; m2 = 0.0; break;
            case Mode::Bell:
                k = 1.0 / (q * A);
                m0 = 1.0; m1 = k * (A * A - 1.0); m2 = 0.0;
                break;
            case Mode::LowShelf:
                g /= std::sqrt (A);
                m0 = 1.0; m1 = k * (A - 1.0); m2 = A * A - 1.0;
                break;
            case Mode::HighShelf:
                g *= std::sqrt (A);
                m0 = A * A; m1 = k * (1.0 - A) * A; m2 = 1.0 - A * A;
                break;
        }
        a1 = 1.0 / (1.0 + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }

    double fs = 44100.0, freq = 1000.0, qValue = 0.7071067811865476, gain = 0.0;
    double a1 = 0.0, a2 = 0.0, a3 = 0.0, m0 = 0.0, m1 = 0.0, m2 = 1.0, ic1 = 0.0, ic2 = 0.0;
    Mode mode = Mode::LowPass;
};
} // namespace ofx::dsp
