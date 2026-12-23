// Unit tests of the shared DSP building blocks (no JUCE).
#include <ofx/test/OfxTest.h>

#include <ofx/dsp/Biquad.h>
#include <ofx/dsp/DelayLine.h>
#include <ofx/dsp/GainComputer.h>
#include <ofx/dsp/Math.h>
#include <ofx/dsp/SmoothedParam.h>

#include <algorithm>

using namespace ofx::dsp;

namespace
{
double measureGainDb (Biquad& f, double fs, double freq)
{
    double peak = 0.0;
    const int n = static_cast<int> (fs);
    for (int i = 0; i < n; ++i)
    {
        const double y = f.process (std::sin (kTwoPi * freq * i / fs));
        if (i > n / 2)
            peak = std::max (peak, std::abs (y));
    }
    return gainToDb (peak);
}
}

OFX_TEST (biquad_lowpass_minus3db_at_cutoff)
{
    for (double fs : { 44100.0, 96000.0 })
    {
        Biquad f;
        f.setCoeffs (makeBiquadCoeffs (BiquadType::LowPass, fs, 1000.0, 0.70710678));
        OFX_CHECK_NEAR (measureGainDb (f, fs, 1000.0), -3.01, 0.1);
        f.reset();
        OFX_CHECK_NEAR (measureGainDb (f, fs, 50.0), 0.0, 0.1);
    }
}

OFX_TEST (biquad_bandpass_unity_at_centre)
{
    Biquad f;
    f.setCoeffs (makeBiquadCoeffs (BiquadType::BandPass, 48000.0, 5000.0, 2.0));
    OFX_CHECK_NEAR (measureGainDb (f, 48000.0, 5000.0), 0.0, 0.1);
}

OFX_TEST (gain_computer_values)
{
    OFX_CHECK_NEAR (compressorGainDb (-30.0, -20.0, 4.0, 0.0), 0.0, 1e-12);
    OFX_CHECK_NEAR (compressorGainDb (-10.0, -20.0, 4.0, 0.0), -7.5, 1e-12);
    OFX_CHECK_NEAR (compressorGainDb (-10.0, -20.0, 50.0, 0.0), -10.0, 1e-12);
    OFX_CHECK_NEAR (compressorGainDb (-20.0, -20.0, 4.0, 10.0), -0.9375, 1e-12);
    // continuity at the knee edges
    OFX_CHECK_NEAR (compressorGainDb (-25.0, -20.0, 4.0, 10.0), 0.0, 1e-12);
    OFX_CHECK_NEAR (compressorGainDb (-15.0, -20.0, 4.0, 10.0), -0.75 * 5.0, 1e-12);
    // upward expansion
    OFX_CHECK (compressorGainDb (-10.0, -20.0, 0.5, 0.0) > 0.0);
}

OFX_TEST (delay_line_exact)
{
    DelayLine d;
    d.prepare (100);
    d.setDelay (37);
    for (int i = 0; i < 300; ++i)
    {
        const double y = d.process (i + 1.0);
        OFX_CHECK (y == (i >= 37 ? i + 1.0 - 37.0 : 0.0));
    }
    d.setDelay (0);
    OFX_CHECK (d.process (5.0) == 5.0);
}

OFX_TEST (smoothed_param_ramps_and_lands)
{
    SmoothedParam s;
    s.prepare (1000.0, 20.0); // 20 samples
    s.setCurrent (0.0);
    s.setTarget (1.0);
    double v = 0.0;
    for (int i = 0; i < 10; ++i)
        v = s.next();
    OFX_CHECK_NEAR (v, 0.5, 1e-9);
    for (int i = 0; i < 10; ++i)
        v = s.next();
    OFX_CHECK (v == 1.0);
    OFX_CHECK (! s.isSmoothing());
}

