#include <ofx/test/ProcessorTests.h>

#include <ExciterIds.h>
#include <ExciterProcessor.h>

using namespace ofx::exciter;
using ofxtest::Rig;
using Plugin = ExciterProcessor;

namespace
{
// level (dB re 1.0 peak) of a sinusoidal component over the last `sec` seconds
double compDb (const ofxtest::Signal& s, double freq, double sec)
{
    const size_t n = (size_t) ofxtest::samples (sec), from = s.size() - n;
    double re = 0, im = 0;
    for (size_t i = 0; i < n; ++i)
    {
        const double ph = 2.0 * ofxtest::kTestPi * freq * (double) (from + i) / ofxtest::sampleRate();
        re += s[from + i] * std::cos (ph);
        im += s[from + i] * std::sin (ph);
    }
    return ofxtest::toDb (2.0 * std::sqrt (re * re + im * im) / (double) n);
}

double nullAgainstDelayed (Rig<Plugin>& rig, const ofxtest::Signal& in)
{
    const auto out = rig.run (in);
    const size_t lat = (size_t) rig.proc.getLatencySamples(), skip = (size_t) ofxtest::samples (0.1);
    return ofxtest::nullDb (ofxtest::Signal (out.l.begin() + (long) (skip + lat), out.l.end()),
                            ofxtest::Signal (in.begin() + (long) skip, in.end() - (long) lat));
}

// out - delayed in
ofxtest::Signal addedSignal (Rig<Plugin>& rig, const ofxtest::Signal& in)
{
    const auto out = rig.run (in);
    const size_t lat = (size_t) rig.proc.getLatencySamples();
    ofxtest::Signal d (in.size(), 0.0f);
    for (size_t i = lat; i < in.size(); ++i)
        d[i] = out.l[i] - in[i - lat];
    return d;
}
} // namespace

OFX_TEST (large_host_blocks_and_reset)
{
    // a host on Linux used 2048-sample blocks, larger than the old 1024-sample dry ring
    ofxtest::checkBlockSizeIndependence<Plugin>();
    auto multi = [] (Rig<Plugin>& r) {
        r.set (ids::type, 1.f);
        r.set (ids::punch, 40.f);
    };
    ofxtest::checkBlockSizeIndependence<Plugin> (multi);
    ofxtest::checkResetClearsState<Plugin>();
    ofxtest::checkResetClearsState<Plugin> (multi);
}

OFX_TEST (fuzz)         { ofxtest::checkFuzz<Plugin>(); }
OFX_TEST (state)        { ofxtest::checkStateRoundTrip<Plugin>(); }
OFX_TEST (mono)         { ofxtest::checkMonoSwitch<Plugin>(); }
OFX_TEST (bypass)       { ofxtest::checkBypass<Plugin>(); }
OFX_TEST (translations) { ofxtest::checkTranslations<Plugin>(); }
OFX_TEST (editor)       { ofxtest::checkEditorRenders<Plugin>(); }
OFX_TEST (param_text)   { ofxtest::checkParameterText<Plugin>(); }
OFX_TEST (presets)      { ofxtest::checkPresetsProcess<Plugin>(); }
OFX_TEST (latency)      { ofxtest::checkLatencyMatchesImpulse<Plugin>(); }

OFX_TEST (classic_mix_zero_is_null)
{
    Rig<Plugin> rig;
    rig.set (ids::mix, 0.f);
    rig.set (ids::noise, 100.f);
    OFX_CHECK (nullAgainstDelayed (rig, ofxtest::noise (ofxtest::samples (1.0), 0.5f, 5)) < -100.0);
}

OFX_TEST (classic_adds_harmonics_above_tune_only)
{
    // Theory. Tone 2 kHz at -6 dBFS (A = 0.501), tune 5 kHz, drive 100 %, harmonics 100 %, tanh mode. Both high-passes
    // are 4th order (two Q = 0.7071 biquads): |H4(2 kHz)| = -33.3 dB and |H4(6 kHz)| = -3.2 dB (44.1 kHz).
    // The saturator sees a = g * A * |H4(2k)| = 126.5 * 0.501 * 0.0216 = 1.37 (g = 30 dB * 4) and outputs
    // tanh(a sin t) / sqrt(g). Its Fourier series (odd only) has b1 = 0.0863 and b3 = 0.00924 (b1 / b3 = +19.4 dB),
    // so the generated 2 kHz is 19.4 dB above the 6 kHz. The output high-pass then weighs them by -33.3 dB and
    // -3.2 dB: added 2k - added 6k = 19.4 - 33.3 + 3.2 = -10.7 dB (-10.9 dB at 96 kHz). The check requires the
    // added 2 kHz to be at least theory - 2 dB = 8.7 dB below the added 6 kHz.
    Rig<Plugin> rig;
    rig.set (ids::tune, 5000.f);
    rig.set (ids::drive, 100.f);
    rig.set (ids::harmonics, 100.f);
    rig.set (ids::mix, 100.f);
    rig.set (ids::mode, 0.f);
    const auto add = addedSignal (rig, ofxtest::sine (ofxtest::samples (1.5), 2000.0, -6.0));
    const double h3 = compDb (add, 6000.0, 0.5), h1 = compDb (add, 2000.0, 0.5);
    OFX_CHECK (h3 > -50.0);
    OFX_CHECK (h1 < h3 - 8.7);
}

OFX_TEST (classic_even_mode_adds_second_harmonic)
{
    Rig<Plugin> rig;
    rig.set (ids::tune, 1000.f);
    rig.set (ids::mode, 1.f);
    rig.set (ids::drive, 100.f);
    rig.set (ids::harmonics, 100.f);
    rig.set (ids::mix, 100.f);
    const auto add = addedSignal (rig, ofxtest::sine (ofxtest::samples (1.5), 3000.0, -12.0));
    OFX_CHECK (compDb (add, 6000.0, 0.5) > compDb (add, 9000.0, 0.5)); // 2nd beats 3rd in the even-rich mode
}

OFX_TEST (multiband_neutral_is_flat)
{
    // the Linkwitz-Riley band sum is an allpass: magnitude flat within 0.1 dB at any frequency
    for (double f : { 60.0, 300.0, 1000.0, 5000.0, 12000.0 })
    {
        Rig<Plugin> rig;
        rig.set (ids::type, 1.f);
        const auto out = rig.run (ofxtest::sine (ofxtest::samples (1.5), f, -6.0));
        OFX_CHECK (std::abs (compDb (out.l, f, 0.5) - (-6.0)) < 0.1);
    }
}

OFX_TEST (multiband_band_drive_adds_third_harmonic)
{
    Rig<Plugin> rig;
    rig.set (ids::type, 1.f);
    rig.set (ids::bandDrive[2], 100.f); // 600...2500 Hz
    const auto add = addedSignal (rig, ofxtest::sine (ofxtest::samples (1.5), 1000.0, -6.0));
    OFX_CHECK (compDb (add, 3000.0, 0.5) > -40.0);
}

OFX_TEST (multiband_width_zero_removes_side)
{
    // pure side signal at 1 kHz lies in band 3; width 0 removes it up to the crossover leakage
    // (theory: about -17 dB), so require at least 12 dB reduction.
    const auto in = ofxtest::sine (ofxtest::samples (1.5), 1000.0, -6.0);
    ofxtest::Signal inv (in.size());
    for (size_t i = 0; i < in.size(); ++i)
        inv[i] = -in[i];
    Rig<Plugin> rig;
    rig.set (ids::type, 1.f);
    rig.set (ids::bandWidth[2], 0.f);
    const auto out = rig.run (in, inv, nullptr, nullptr, 480);
    OFX_CHECK (compDb (out.l, 1000.0, 0.5) < compDb (in, 1000.0, 0.5) - 12.0);
}
