#include <ofx/test/ProcessorTests.h>

#include <BassHarmonicsIds.h>
#include <BassHarmonicsProcessor.h>

using namespace ofx::bassharmonics;
using ofxtest::Rig;
using Plugin = BassHarmonicsProcessor;

namespace
{
// level (dB re 1.0 peak) of a sinusoidal component, Goertzel-like projection over the last `sec` seconds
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
} // namespace

OFX_TEST (fuzz)         { ofxtest::checkFuzz<Plugin>(); }
OFX_TEST (state)        { ofxtest::checkStateRoundTrip<Plugin>(); }
OFX_TEST (mono)         { ofxtest::checkMonoSwitch<Plugin>(); }
OFX_TEST (bypass)       { ofxtest::checkBypass<Plugin>(); }
OFX_TEST (translations) { ofxtest::checkTranslations<Plugin>(); }
OFX_TEST (editor)       { ofxtest::checkEditorRenders<Plugin>(); }
OFX_TEST (param_text)   { ofxtest::checkParameterText<Plugin>(); }
OFX_TEST (presets)      { ofxtest::checkPresetsProcess<Plugin>(); }
OFX_TEST (latency)      { ofxtest::checkLatencyMatchesImpulse<Plugin>(); }

OFX_TEST (zero_amounts_are_null)
{
    Rig<Plugin> rig;
    rig.set (ids::harmonics, 0.f);
    rig.set (ids::subAmount, 0.f);
    const auto in = ofxtest::noise (ofxtest::samples (1.0), 0.5f, 3);
    const auto out = rig.run (in);
    const size_t skip = (size_t) ofxtest::samples (0.1);
    OFX_CHECK (ofxtest::nullDb (ofxtest::Signal (out.l.begin() + (long) skip, out.l.end()),
                                ofxtest::Signal (in.begin() + (long) skip, in.end())) < -100.0);
}

OFX_TEST (harmonics_of_60hz)
{
    Rig<Plugin> rig;
    rig.set (ids::mode, 0.f);
    rig.set (ids::harmonics, 100.f);
    const auto out = rig.run (ofxtest::sine (ofxtest::samples (2.0), 60.0, -12.0));
    const double f0 = compDb (out.l, 60.0, 1.0);
    OFX_CHECK (compDb (out.l, 120.0, 1.0) - f0 >= -30.0);
    OFX_CHECK (compDb (out.l, 180.0, 1.0) - f0 >= -30.0);
}

OFX_TEST (original_bass_removed_leaves_harmonics)
{
    Rig<Plugin> rig;
    rig.set (ids::mode, 0.f);
    rig.set (ids::harmonics, 100.f);
    rig.set (ids::origBass, -60.f);
    const auto out = rig.run (ofxtest::sine (ofxtest::samples (2.0), 40.0, -12.0));
    // with the original band at -inf only the 4th-order high-pass (100 Hz) remains: -32 dB at 40 Hz,
    // so the fundamental must be at least 25 dB down while the generated 80 Hz harmonic stays present
    OFX_CHECK (compDb (out.l, 40.0, 1.0) < -12.0 - 25.0);
    OFX_CHECK (compDb (out.l, 80.0, 1.0) > -12.0 - 30.0);
}

OFX_TEST (subharmonic_of_80hz)
{
    Rig<Plugin> rig;
    rig.set (ids::mode, 1.f);
    rig.set (ids::subAmount, 100.f);
    const auto out = rig.run (ofxtest::sine (ofxtest::samples (2.0), 80.0, -12.0));
    OFX_CHECK (compDb (out.l, 40.0, 1.0) - compDb (out.l, 80.0, 1.0) >= -20.0);
}

OFX_TEST (monitor_selects_generator)
{
    Rig<Plugin> rig;
    rig.set (ids::mode, 0.f);
    rig.set (ids::monitor, 2.f); // sub only, but sub is disabled in harmonics mode
    const auto out = rig.run (ofxtest::sine (ofxtest::samples (1.0), 60.0, -12.0));
    OFX_CHECK (ofxtest::peakDbTail (out.l, 0.3) < -90.0);
}

// the host resets on transport stop: the next start must not replay audio from before (clicks)
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::bassharmonics::BassHarmonicsProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::bassharmonics::BassHarmonicsProcessor>(); }
