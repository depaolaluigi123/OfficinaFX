#include <ofx/test/ProcessorTests.h>

#include <AutoLevelIds.h>
#include <AutoLevelProcessor.h>

using namespace ofx::autolevel;
using ofxtest::Rig;
using Plugin = AutoLevelProcessor;

namespace
{
// Level convention: RMS of the (mono-summed) input. A sine of peak P dBFS has RMS P - 3.01 dB.
void setupFast (Rig<Plugin>& r)
{
    r.set (ids::speed, (float) kFast); // 200 ms time constant: 5 constants = 1 s
    r.set (ids::target, -20.f);
    r.set (ids::rangeMin, -24.f);
    r.set (ids::rangeMax, 24.f);
}
} // namespace

OFX_TEST (step_converges_to_target)
{
    Rig<Plugin> rig;
    setupFast (rig);
    const auto in = ofxtest::concat ({ ofxtest::sine (ofxtest::samples (4.0), 1000.0, -30.0),
                                       ofxtest::sine (ofxtest::samples (4.0), 1000.0, -10.0) });
    const auto out = rig.run (in);
    const size_t half = in.size() / 2;
    OFX_CHECK_NEAR (ofxtest::rmsDb (out.l, half - (size_t) ofxtest::samples (0.3), half), -20.0, 1.0);
    OFX_CHECK_NEAR (ofxtest::rmsDb (out.l, out.l.size() - (size_t) ofxtest::samples (0.3)), -20.0, 1.0);
}

OFX_TEST (gain_never_exceeds_range)
{
    Rig<Plugin> rig;
    setupFast (rig);
    rig.set (ids::rangeMin, -3.f);
    rig.set (ids::rangeMax, 6.f);
    const auto loud = ofxtest::sine (ofxtest::samples (4.0), 1000.0, -6.0);
    const auto quiet = ofxtest::sine (ofxtest::samples (4.0), 1000.0, -40.0);
    const auto o1 = rig.run (loud);
    OFX_CHECK_NEAR (ofxtest::peakDbTail (o1.l, 0.3) - ofxtest::peakDbTail (loud, 0.3), -3.0, 0.2);
    Rig<Plugin> rig2;
    setupFast (rig2);
    rig2.set (ids::rangeMax, 6.f);
    const auto o2 = rig2.run (quiet);
    OFX_CHECK_NEAR (ofxtest::peakDbTail (o2.l, 0.3) - ofxtest::peakDbTail (quiet, 0.3), 6.0, 0.2);
}

OFX_TEST (below_sensitivity_the_gain_is_frozen)
{
    Rig<Plugin> rig;
    setupFast (rig);
    rig.set (ids::sensitivity, 100.f); // idle threshold = -20 dB RMS
    const auto quiet = ofxtest::sine (ofxtest::samples (3.0), 1000.0, -50.0);
    const auto o1 = rig.run (quiet);
    OFX_CHECK_NEAR (ofxtest::peakDbTail (o1.l, 0.3) - ofxtest::peakDbTail (quiet, 0.3), 0.0, 0.05);

    // after a loud passage (level control active, gain = -7 dB) a quiet one keeps that same gain
    const auto in = ofxtest::concat ({ ofxtest::sine (ofxtest::samples (4.0), 1000.0, -10.0),
                                       ofxtest::sine (ofxtest::samples (2.0), 1000.0, -50.0) });
    Rig<Plugin> r2;
    setupFast (r2);
    r2.set (ids::sensitivity, 100.f);
    const auto o2 = r2.run (in);
    OFX_CHECK_NEAR (ofxtest::peakDbTail (o2.l, 0.3) - (-50.0), -7.0, 0.5);
}

OFX_TEST (write_exposes_fader_as_parameter)
{
    Rig<Plugin> rig;
    setupFast (rig);
    rig.set (ids::write, 1.f);
    rig.run (ofxtest::sine (ofxtest::samples (4.0), 1000.0, -10.0));
    rig.proc.flushHostWrites(); // normally done by the message-thread timer
    OFX_CHECK_NEAR (rig.get (ids::controlGain), -7.0, 0.5);
}

OFX_TEST (music_sidechain_raises_the_target)
{
    const auto in = ofxtest::sine (ofxtest::samples (5.0), 1000.0, -26.0); // RMS -29: wanted gain 21 dB, inside range
    const auto music = ofxtest::sine (ofxtest::samples (5.0), 200.0, -3.0); // RMS -6 dB: 14 dB over target, capped at 12
    Rig<Plugin> rig (true);
    setupFast (rig);
    rig.set (ids::musicSensitivity, 100.f);
    const auto o = rig.run (in, in, &music, &music);
    OFX_CHECK_NEAR (ofxtest::rmsDb (o.l, o.l.size() - (size_t) ofxtest::samples (0.3)), -8.0, 1.0);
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
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::autolevel::AutoLevelProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::autolevel::AutoLevelProcessor>(); }
