#include <ofx/test/ProcessorTests.h>

#include <UpwardDownwardCompressorIds.h>
#include <UpwardDownwardCompressorProcessor.h>

using namespace ofx::upwarddownwardcompressor;
using ofxtest::Rig;
using Plugin = UpwardDownwardCompressorProcessor;

// Expected values derived from the design: upward boost = min(24 dB * amount, (thr - level) * amount).
OFX_TEST (low_level_tone_is_lifted)
{
    Rig<Plugin> rig;
    rig.set (ids::lowLevel, 100.f);
    rig.set (ids::lowThr, -30.f); // tone RMS is -53 dB: wanted boost = min(24, 23) = 23 dB
    const auto in = ofxtest::sine (ofxtest::samples (3.0), 1000.0, -50.0);
    const auto out = rig.run (in);
    const double gain = ofxtest::peakDbTail (out.l, 0.3) - ofxtest::peakDbTail (in, 0.3);
    OFX_CHECK (gain >= 10.0);
}

OFX_TEST (tone_below_gate_is_not_boosted)
{
    Rig<Plugin> rig;
    rig.set (ids::lowLevel, 100.f);
    rig.set (ids::lowThr, -30.f);
    rig.set (ids::leveler, 1.f);
    rig.set (ids::gateThr, -50.f);
    const auto in = ofxtest::sine (ofxtest::samples (3.0), 1000.0, -60.0);
    const auto out = rig.run (in);
    OFX_CHECK_NEAR (ofxtest::peakDbTail (out.l, 0.3) - ofxtest::peakDbTail (in, 0.3), 0.0, 0.2);
}

OFX_TEST (high_level_is_compressed)
{
    Rig<Plugin> rig;
    rig.set (ids::highLevel, 100.f); // ratio 10:1, threshold -12 dB RMS; tone RMS = -3 dB
    const auto in = ofxtest::sine (ofxtest::samples (2.0), 1000.0, 0.0);
    const auto out = rig.run (in);
    // steady state reduction = 9 dB * 0.9 = 8.1 dB
    OFX_CHECK_NEAR (ofxtest::peakDbTail (out.l, 0.3), -8.1, 0.6);
}

OFX_TEST (ceiling_is_never_exceeded)
{
    Rig<Plugin> rig;
    rig.set (ids::ceiling, -3.f);
    rig.set (ids::outGain, 12.f);
    const auto out = rig.run (ofxtest::noise (ofxtest::samples (1.0), 1.0f));
    OFX_CHECK (ofxtest::peakDb (out.l) <= -3.0 + 0.001);
    OFX_CHECK (ofxtest::peakDb (out.r) <= -3.0 + 0.001);
}

OFX_TEST (default_is_transparent)
{
    Rig<Plugin> rig;
    const auto in = ofxtest::sine (ofxtest::samples (0.5), 1000.0, -12.0);
    const auto out = rig.run (in);
    OFX_CHECK_NEAR (ofxtest::peakDbTail (out.l, 0.2), ofxtest::peakDbTail (in, 0.2), 0.05);
}

OFX_TEST (fuzz) { ofxtest::checkFuzz<Plugin>(); }
OFX_TEST (state_round_trip) { ofxtest::checkStateRoundTrip<Plugin>(); }
OFX_TEST (mono_switch) { ofxtest::checkMonoSwitch<Plugin>(); }
OFX_TEST (bypass) { ofxtest::checkBypass<Plugin>(); }
OFX_TEST (translations) { ofxtest::checkTranslations<Plugin>(); }
OFX_TEST (parameter_text) { ofxtest::checkParameterText<Plugin>(); }
OFX_TEST (presets_process) { ofxtest::checkPresetsProcess<Plugin>(); }
OFX_TEST (editor_renders) { ofxtest::checkEditorRenders<Plugin>(); }

// the host resets on transport stop: the next start must not replay audio from before (clicks)
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::upwarddownwardcompressor::UpwardDownwardCompressorProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::upwarddownwardcompressor::UpwardDownwardCompressorProcessor>(); }
