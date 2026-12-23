#include <ofx/test/ProcessorTests.h>

#include <ParallelHarmonicsIds.h>
#include <ParallelHarmonicsProcessor.h>

using namespace ofx::parallelharmonics;
using ofxtest::Rig;
using Plugin = ParallelHarmonicsProcessor;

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

// edge generator only, full-range input (pre-EQ bypassed unless asked otherwise)
void edgeOnly (Rig<Plugin>& rig, float mode)
{
    rig.set (ids::harmonicsMode, mode);
    rig.set (ids::bodyReturn, -60.f);
    rig.set (ids::edgeReturn, 0.f);
    rig.set (ids::mix, 100.f);
    rig.set (ids::eqBypass, 1.f);
}
} // namespace

OFX_TEST (large_host_blocks_and_reset)
{
    // a host on Linux used 2048-sample blocks, larger than the old 1024-sample dry ring
    ofxtest::checkBlockSizeIndependence<Plugin>();
    auto tape = [] (Rig<Plugin>& r) { r.set (ids::tapeSpeed, 2.f); };
    ofxtest::checkBlockSizeIndependence<Plugin> (tape);
    ofxtest::checkResetClearsState<Plugin>();
    ofxtest::checkResetClearsState<Plugin> (tape);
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

OFX_TEST (mix_zero_is_null)
{
    for (float speed : { 0.f, 2.f })
    {
        Rig<Plugin> rig;
        rig.set (ids::mix, 0.f);
        rig.set (ids::tapeSpeed, speed);
        const auto in = ofxtest::noise (ofxtest::samples (1.0), 0.5f, 9);
        const auto out = rig.run (in);
        const size_t lat = (size_t) rig.proc.getLatencySamples(), skip = (size_t) ofxtest::samples (0.1);
        OFX_CHECK (ofxtest::nullDb (ofxtest::Signal (out.l.begin() + (long) (skip + lat), out.l.end()),
                                    ofxtest::Signal (in.begin() + (long) skip, in.end() - (long) lat)) < -100.0);
    }
}

OFX_TEST (even_mode_second_beats_third)
{
    // parity: u = tanh(g x) is odd, u^2 is even, so only even harmonics exist (3rd limited by numerical noise);
    // require a 30 dB margin.
    Rig<Plugin> rig;
    edgeOnly (rig, 0.f);
    const auto out = rig.run (ofxtest::sine (ofxtest::samples (1.5), 1000.0, -12.0));
    const double h2 = compDb (out.l, 2000.0, 0.5), h3 = compDb (out.l, 3000.0, 0.5);
    OFX_CHECK (h2 > -60.0);
    OFX_CHECK (h2 >= h3 + 30.0);
}

OFX_TEST (odd_mode_third_beats_second)
{
    Rig<Plugin> rig;
    edgeOnly (rig, 1.f);
    const auto out = rig.run (ofxtest::sine (ofxtest::samples (1.5), 1000.0, -12.0));
    const double h2 = compDb (out.l, 2000.0, 0.5), h3 = compDb (out.l, 3000.0, 0.5);
    OFX_CHECK (h3 > -60.0);
    OFX_CHECK (h3 >= h2 + 30.0);
}

OFX_TEST (pre_eq_gates_generator)
{
    // edge band 1 is a 1.5 kHz 2nd-order high-pass: a 200 Hz tone reaches the generator 35 dB down,
    // so the generated 2nd harmonic with the EQ active must be at least 20 dB below the bypassed one.
    Rig<Plugin> a, b;
    edgeOnly (a, 0.f);
    edgeOnly (b, 0.f);
    b.set (ids::eqBypass, 0.f);
    const auto in = ofxtest::sine (ofxtest::samples (1.5), 200.0, -6.0);
    const double raw = compDb (a.run (in).l, 400.0, 0.5), eqd = compDb (b.run (in).l, 400.0, 0.5);
    OFX_CHECK (eqd < raw - 20.0);
}

OFX_TEST (tape_stage_stays_bounded)
{
    Rig<Plugin> rig;
    rig.set (ids::tapeSpeed, 1.f);
    rig.set (ids::tapeDepth, 100.f);
    rig.set (ids::edgeSend, 36.f);
    rig.set (ids::bodySend, 36.f);
    rig.set (ids::edgeReturn, 12.f);
    rig.set (ids::bodyReturn, 12.f);
    const auto out = rig.run (ofxtest::noise (ofxtest::samples (1.0), 1.0f, 4));
    OFX_CHECK (ofxtest::allFinite (out.l) && ofxtest::isBounded (out.l, 16.0f));
}
