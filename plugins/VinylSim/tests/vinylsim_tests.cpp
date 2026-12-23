#include <ofx/test/ProcessorTests.h>

#include <VinylSimIds.h>
#include <VinylSimProcessor.h>

using namespace ofx::vinylsim;
using ofxtest::Rig;

namespace
{
using Plugin = VinylSimProcessor;
const double kPi = 3.14159265358979323846;
} // namespace

// Spec: all amounts 0 and quality 100 = transparent within +/-0.5 dB.
OFX_TEST (defaults_are_transparent)
{
    for (double f : { 100.0, 1000.0, 8000.0 })
    {
        Rig<Plugin> rig;
        const auto in = ofxtest::sine (ofxtest::samples (0.5), f, -12.0);
        const auto out = rig.run (in);
        OFX_CHECK_NEAR (ofxtest::peakDbTail (out.l, 0.2), ofxtest::peakDbTail (in, 0.2), 0.5);
        OFX_CHECK_NEAR (ofxtest::peakDbTail (out.r, 0.2), ofxtest::peakDbTail (in, 0.2), 0.5);
    }
}

OFX_TEST (silence_stays_silent_at_defaults)
{
    Rig<Plugin> rig;
    const auto out = rig.run (ofxtest::silence (ofxtest::samples (0.3)));
    OFX_CHECK (ofxtest::peakLinear (out.l) <= ofxtest::kSampleTolerance && ofxtest::peakLinear (out.r) <= ofxtest::kSampleTolerance);
}

// Spec: the noise-only monitor contains no input. Same noise settings, different inputs -> identical output.
OFX_TEST (noise_only_monitor_contains_no_input)
{
    auto run = [] (const ofxtest::Signal& in) {
        Rig<Plugin> rig;
        rig.set (ids::noise, -9.0f);
        rig.set (ids::crackle, -7.0f);
        rig.set (ids::clicks, -8.0f);
        rig.set (ids::hum, -10.5f);
        rig.set (ids::monitor, 1.0f);
        return rig.run (in);
    };
    const int n = ofxtest::samples (0.5);
    const auto a = run (ofxtest::sine (n, 1000.0, -6.0));
    const auto b = run (ofxtest::silence (n));
    OFX_CHECK (ofxtest::peakDb (a.l) > -60.0); // there is noise
    OFX_CHECK (a.l == b.l && a.r == b.r);
}

// Theory: hum = 0 dB (the top of the control) gives a 0.1 sine plus a 0.03 second harmonic -> rms = sqrt((0.1^2 + 0.03^2) / 2) = 0.0738.
OFX_TEST (hum_level_matches_theory)
{
    Rig<Plugin> rig;
    rig.set (ids::hum, 0.0f);
    const auto out = rig.run (ofxtest::silence (ofxtest::samples (1.0)));
    OFX_CHECK_NEAR (ofxtest::rmsDb (out.l, (size_t) ofxtest::samples (0.2)), 20.0 * std::log10 (std::sqrt ((0.01 + 0.0009) / 2.0)), 0.2);
}

OFX_TEST (hiss_grows_with_noise_control)
{
    double last = -300.0;
    for (float v : { -40.0f, -16.0f, 0.0f })
    {
        Rig<Plugin> rig;
        rig.set (ids::noise, v);
        const auto out = rig.run (ofxtest::silence (ofxtest::samples (0.5)));
        const double level = ofxtest::rmsDb (out.l, (size_t) ofxtest::samples (0.1));
        OFX_CHECK (level > last + 3.0);
        last = level;
    }
    OFX_CHECK (last < 0.0 && last > -60.0);
}

// The level controls are in dB: 6 dB less on the control is 6 dB less noise (hiss and rumble scale together).
OFX_TEST (noise_control_is_in_db)
{
    auto level = [] (float db) {
        Rig<Plugin> rig;
        rig.set (ids::noise, db);
        const auto out = rig.run (ofxtest::silence (ofxtest::samples (1.0)));
        return ofxtest::rmsDb (out.l, (size_t) ofxtest::samples (0.2));
    };
    OFX_CHECK_NEAR (level (0.0f) - level (-12.0f), 12.0, 0.1);
}

// Knob 0 % is -inf dB, 1 % is -99 dB, 100 % is 0 dB.
OFX_TEST (level_control_mapping)
{
    Plugin proc;
    auto* prm = proc.getState().getParameter (ids::noise);
    OFX_CHECK (prm->getText (0.0f, 16).containsIgnoreCase ("inf"));
    OFX_CHECK_NEAR (prm->convertFrom0to1 (0.01f), -99.0, 1.0e-4);
    OFX_CHECK_NEAR (prm->convertFrom0to1 (1.0f), 0.0, 1.0e-4);
    OFX_CHECK_NEAR (prm->convertTo0to1 (-99.0f), 0.01, 1.0e-5);
    auto level = [] (float db) {
        Rig<Plugin> rig;
        rig.set (ids::noise, db);
        const auto out = rig.run (ofxtest::silence (ofxtest::samples (1.0)));
        return ofxtest::rmsDb (out.l, (size_t) ofxtest::samples (0.2));
    };
    OFX_CHECK_NEAR (level (0.0f) - level (kLevelMinDb), 99.0, 0.1);
}

// The bottom of each level control is -inf dB: exact silence.
OFX_TEST (level_controls_off_are_silent)
{
    Rig<Plugin> rig;
    for (auto* id : { ids::noise, ids::crackle, ids::clicks, ids::scratches, ids::hum })
        rig.set (id, kLevelOffDb);
    const auto out = rig.run (ofxtest::silence (ofxtest::samples (0.3)));
    OFX_CHECK (ofxtest::peakLinear (out.l) <= ofxtest::kSampleTolerance && ofxtest::peakLinear (out.r) <= ofxtest::kSampleTolerance);
}

OFX_TEST (generation_loses_high_frequencies)
{
    Rig<Plugin> rig;
    rig.set (ids::generation, 3.0f);
    const auto in = ofxtest::sine (ofxtest::samples (0.5), 10000.0, -12.0);
    const auto out = rig.run (in);
    OFX_CHECK (ofxtest::peakDbTail (out.l, 0.2) < ofxtest::peakDbTail (in, 0.2) - 3.0);
    Rig<Plugin> rig2;
    rig2.set (ids::generation, 3.0f);
    const auto low = rig2.run (ofxtest::sine (ofxtest::samples (0.5), 200.0, -12.0));
    OFX_CHECK_NEAR (ofxtest::peakDbTail (low.l, 0.2), -12.0, 1.0);
}

OFX_TEST (wow_modulates_pitch_without_changing_level)
{
    Rig<Plugin> rig;
    rig.set (ids::wowDepth, 30.0f);
    const auto out = rig.run (ofxtest::sine (ofxtest::samples (2.0), 1000.0, -12.0));
    OFX_CHECK_NEAR (ofxtest::rmsDb (out.l, (size_t) ofxtest::samples (0.5)), -12.0 - 3.01, 0.3);
}

OFX_TEST (stop_effect_ends_in_silence)
{
    Rig<Plugin> rig;
    rig.set (ids::stopEffect, 1.0f);
    const auto out = rig.run (ofxtest::sine (ofxtest::samples (3.5), 440.0, -12.0));
    OFX_CHECK (ofxtest::peakDbTail (out.l, 0.3) < -60.0);
    OFX_CHECK (ofxtest::isBounded (out.l, 2.0f));
}

OFX_TEST (mix_zero_passes_dry)
{
    Rig<Plugin> rig;
    rig.set (ids::generation, 3.0f);
    rig.set (ids::mix, 0.0f);
    const auto in = ofxtest::noise (ofxtest::samples (0.3), 0.3f, 3);
    const auto out = rig.run (in);
    ofxtest::Signal shifted (in.size(), 0.0f);
    for (size_t i = Engine::kBase; i < in.size(); ++i)
        shifted[i] = in[i - Engine::kBase];
    OFX_CHECK (ofxtest::nullDb (out.l, shifted) < -100.0);
}

OFX_TEST (latency_matches) { ofxtest::checkLatencyMatchesImpulse<Plugin>(); }
OFX_TEST (fuzz) { ofxtest::checkFuzz<Plugin>(); }
OFX_TEST (state_round_trip) { ofxtest::checkStateRoundTrip<Plugin>(); }
OFX_TEST (mono_switch) { ofxtest::checkMonoSwitch<Plugin>(); }
OFX_TEST (bypass) { ofxtest::checkBypass<Plugin>(); }
OFX_TEST (translations) { ofxtest::checkTranslations<Plugin>(); }
OFX_TEST (parameter_text) { ofxtest::checkParameterText<Plugin>(); }
OFX_TEST (presets_process) { ofxtest::checkPresetsProcess<Plugin>(); }
OFX_TEST (editor_renders) { ofxtest::checkEditorRenders<Plugin>(); }

// the host resets on transport stop: the next start must not replay audio from before (clicks)
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::vinylsim::VinylSimProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::vinylsim::VinylSimProcessor>(); }
