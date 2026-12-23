// OfficinaFX - true-peak (inter-sample peak) estimate, 4x oversampled (ITU-R BS.1770 style). GPLv3.
#pragma once

#include <ofx/dsp/Fft.h>
#include <ofx/dsp/Math.h>

#include <array>

namespace ofx::dsp
{
/** 4x interpolation with a 49-tap windowed-sinc FIR split into four polyphase branches. Branch 0 is
    the (delayed) input itself, branches 1-3 are the inter-sample values. process() returns the
    largest |value| among the four interpolated samples. Accurate to about 0.1 dB up to ~0.4 fs. */
class TruePeakDetector
{
public:
    TruePeakDetector() noexcept
    {
        for (int n = 0; n < kTaps; ++n)
        {
            const double m = n - kCentre;
            const double sinc = m == 0.0 ? 1.0 : std::sin (kPi * m / 4.0) / (kPi * m / 4.0);
            taps[(size_t) n] = sinc * blackmanHarris (n, kTaps);
        }
        reset();
    }

    void reset() noexcept
    {
        history.fill (0.0);
        pos = 0;
        maxPeak = 0.0;
    }

    /** Feed one sample; returns the true-peak magnitude (linear) of the 4 interpolated points. */
    double process (double x) noexcept
    {
        pos = (pos + 1) % kHistory;
        history[(size_t) pos] = x;
        double peak = 0.0;
        for (int phase = 0; phase < 4; ++phase)
        {
            double acc = 0.0;
            for (int k = 0, n = phase; n < kTaps; ++k, n += 4)
                acc += taps[(size_t) n] * history[(size_t) ((pos - k + kHistory) % kHistory)];
            peak = std::max (peak, std::abs (acc));
        }
        maxPeak = std::max (maxPeak, peak);
        return peak;
    }

    /** Largest true peak since reset(), linear and in dB. */
    double getMaxPeak() const noexcept { return maxPeak; }
    double getMaxPeakDb() const noexcept { return gainToDb (maxPeak); }

private:
    static constexpr int kTaps = 49, kCentre = 24, kHistory = 16;
    std::array<double, kTaps> taps {};
    std::array<double, kHistory> history {};
    int pos = 0;
    double maxPeak = 0.0;
};
} // namespace ofx::dsp
