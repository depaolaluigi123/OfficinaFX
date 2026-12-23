// Tests of Officina VCA Compressor (see plugins/VCACompressor/SPEC.md). Run by CTest at 44.1 and 96 kHz.
#include <ofx/test/ProcessorTests.h>

#include <VCACompressorEngine.h>
#include <VCACompressorIds.h>
#include <VCACompressorProcessor.h>

using namespace ofx::vcacompressor;
using ofxtest::Rig;
using ofxtest::Signal;

namespace
{
using Plugin = VCACompressorProcessor;

/** Steady 1 kHz sine, returns the tail peak (dBFS) of the left output. */
double steadyOut (Rig<Plugin>& rig, double levelDb, double seconds = 1.5, double freq = 1000.0)
{
    const auto out = rig.run (ofxtest::sine (ofxtest::samples (seconds), freq, levelDb));
    return ofxtest::peakDbTail (out.l, 0.2);
}

void classicHard (Rig<Plugin>& rig, double thr = -20.0, double ratio = 4.0)
{
    rig.set (ids::model, (float) kModelRms);
    rig.set (ids::knee, (float) kHard);
    rig.set (ids::threshold, (float) thr);
    rig.set (ids::ratio, (float) ratio);
    rig.set (ids::attack, 1.0f);
    rig.set (ids::release, 100.0f);
}
} // namespace

OFX_TEST (static_ratio_classic_4_to_1)
{
    for (double level : { -8.0, -2.0 })
    {
        Rig<Plugin> rig;
        classicHard (rig);
        const double expected = -20.0 + (level + 20.0) / 4.0;
        OFX_CHECK_NEAR (steadyOut (rig, level), expected, 0.5);
    }
}

OFX_TEST (static_ratio_peak_models)
{
    for (int model : { kModelStepped, kModelPeak })
    {
        Rig<Plugin> rig;
        classicHard (rig, -20.0, 4.0);
        rig.set (ids::model, (float) model);
        rig.set (ids::attack, 1.0f);
        const double expected = -20.0 + 12.0 / 4.0;
        OFX_CHECK_NEAR (steadyOut (rig, -8.0), expected, 0.6);
    }
}

OFX_TEST (feedback_reduces_less_than_feed_forward)
{
    double out[2];
    for (int topo : { kFeedForward, kFeedback })
    {
        Rig<Plugin> rig;
        classicHard (rig);
        rig.set (ids::detectorTopology, (float) topo);
        out[topo] = steadyOut (rig, -8.0);
    }
    OFX_CHECK (out[kFeedback] > out[kFeedForward] + 1.0);
}

OFX_TEST (auto_release_recovers_faster_after_short_bursts)
{
    const double fs = ofxtest::sampleRate();
    auto probeDeficit = [&] (double burstSeconds)
    {
        Rig<Plugin> rig;
        classicHard (rig, -20.0, 6.0);
        rig.set (ids::model, (float) kModelPeak);
        rig.set (ids::autoRelease, 1.0f);
        const int nb = ofxtest::samples (burstSeconds), np = ofxtest::samples (0.4);
        Signal in = ofxtest::concat ({ ofxtest::sine (ofxtest::samples (0.2), 220.0, -50.0, fs),
                                       ofxtest::sine (nb, 220.0, -6.0, fs), ofxtest::sine (np, 220.0, -50.0, fs) });
        const auto out = rig.run (in);
        const size_t from = (size_t) (ofxtest::samples (0.2) + nb + ofxtest::samples (0.15));
        return -50.0 - ofxtest::peakDb (out.l, from, from + (size_t) ofxtest::samples (0.05));
    };
    const double shortDeficit = probeDeficit (0.05), longDeficit = probeDeficit (2.0);
    OFX_CHECK (longDeficit > shortDeficit + 1.0);
}

OFX_TEST (mix_zero_is_dry)
{
    Rig<Plugin> rig;
    classicHard (rig, -30.0, 10.0);
    rig.set (ids::mix, 0.0f);
    const auto in = ofxtest::noise (ofxtest::samples (0.5), 0.5f, 3);
    const auto out = rig.run (in);
    double maxDiff = 0.0;
    for (size_t i = 0; i < in.size(); ++i)
        maxDiff = std::max (maxDiff, (double) std::abs (in[i] - out.l[i]));
    OFX_CHECK (maxDiff < 1.0e-6);
}

OFX_TEST (bus_model_snaps_to_its_steps)
{
    OFX_CHECK_NEAR (Engine::effectiveRatio (kModelStepped, 3.0), 4.0, 1.0e-9);
    OFX_CHECK_NEAR (Engine::effectiveRatio (kModelStepped, 1.6), 1.5, 1.0e-9);
    OFX_CHECK_NEAR (Engine::effectiveAttack (kModelStepped, 8.0), 10.0, 1.0e-9);
    OFX_CHECK_NEAR (Engine::effectiveRelease (kModelStepped, 500.0), 600.0, 1.0e-9);
    OFX_CHECK_NEAR (Engine::effectiveRatio (kModelPeak, 20.0), 10.0, 1.0e-9);
    OFX_CHECK_NEAR (Engine::effectiveRatio (kModelRms, 20.0), 20.0, 1.0e-9);
}

OFX_TEST (dual_mode_leaves_the_quiet_channel_alone)
{
    const auto loud = ofxtest::sine (ofxtest::samples (1.0), 1000.0, -4.0);
    const auto quiet = ofxtest::sine (ofxtest::samples (1.0), 1000.0, -40.0);
    double rightLevel[2];
    for (int link : { kStereo, kDual })
    {
        Rig<Plugin> rig;
        classicHard (rig, -20.0, 8.0);
        rig.set (ids::linkMode, (float) link);
        const auto out = rig.run (loud, quiet);
        rightLevel[link] = ofxtest::peakDbTail (out.r, 0.2);
    }
    OFX_CHECK_NEAR (rightLevel[kDual], -40.0, 0.2);
    OFX_CHECK (rightLevel[kStereo] < -45.0);
}

OFX_TEST (sc_tilt_makes_low_frequencies_trigger_less)
{
    double out[2];
    for (int on : { 0, 1 })
    {
        Rig<Plugin> rig;
        classicHard (rig, -30.0, 8.0);
        rig.set (ids::scTilt, (float) on);
        out[on] = steadyOut (rig, -12.0, 1.5, 60.0);
    }
    OFX_CHECK (out[1] > out[0] + 3.0);
}

OFX_TEST (analog_noise_only_when_requested)
{
    {
        Rig<Plugin> rig;
        const auto out = rig.run (ofxtest::silence (ofxtest::samples (0.3)));
        OFX_CHECK (ofxtest::peakLinear (out.l) <= ofxtest::kSampleTolerance);
    }
    Rig<Plugin> rig;
    rig.set (ids::analog, 100.0f);
    const auto out = rig.run (ofxtest::silence (ofxtest::samples (0.3)));
    const double p = ofxtest::peakDb (out.l);
    OFX_CHECK (p > -140.0 && p <= -99.5);
}

OFX_TEST (auto_makeup_raises_the_level)
{
    double out[2];
    for (int on : { 0, 1 })
    {
        Rig<Plugin> rig;
        classicHard (rig, -24.0, 4.0);
        rig.set (ids::autoMakeup, (float) on);
        out[on] = steadyOut (rig, -12.0);
    }
    OFX_CHECK (out[1] > out[0] + 3.0);
}

OFX_TEST (latency_is_zero) { ofxtest::checkLatencyMatchesImpulse<Plugin>(); }
OFX_TEST (fuzz) { ofxtest::checkFuzz<Plugin>(); }
OFX_TEST (state_round_trip) { ofxtest::checkStateRoundTrip<Plugin>(); }
OFX_TEST (mono_switch) { ofxtest::checkMonoSwitch<Plugin>(); }
OFX_TEST (bypass) { ofxtest::checkBypass<Plugin>(); }
OFX_TEST (translations) { ofxtest::checkTranslations<Plugin>(); }
OFX_TEST (parameter_text) { ofxtest::checkParameterText<Plugin>(); }
OFX_TEST (presets_process) { ofxtest::checkPresetsProcess<Plugin>(); }
OFX_TEST (editor_renders) { ofxtest::checkEditorRenders<Plugin>(); }

// the host resets on transport stop: the next start must not replay audio from before (clicks)
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::vcacompressor::VCACompressorProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::vcacompressor::VCACompressorProcessor>(); }
