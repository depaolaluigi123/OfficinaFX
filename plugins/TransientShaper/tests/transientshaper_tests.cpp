// Tests of Officina Transient Shaper. Run by CTest at 44.1 and 96 kHz.
#include <ofx/test/ProcessorTests.h>

#include <TransientShaperIds.h>
#include <TransientShaperProcessor.h>

using namespace ofx::transientshaper;
using ofxtest::Rig;
using ofxtest::Signal;

namespace
{
using Plugin = TransientShaperProcessor;

constexpr double kOnset = 0.1; // seconds of silence before the burst

/** Drum-like burst: a sine with an exponentially decaying envelope (time constant tau seconds). */
Signal burst (double peakDb, double freq = 1000.0, double tau = 0.060, double seconds = 0.7)
{
    const double fs = ofxtest::sampleRate();
    const int n = ofxtest::samples (seconds), start = ofxtest::samples (kOnset);
    Signal s ((size_t) n, 0.0f);
    const double amp = ofxtest::fromDb (peakDb);
    for (int i = start; i < n; ++i)
    {
        const double t = (double) (i - start) / fs;
        s[(size_t) i] = (float) (amp * std::exp (-t / tau) * std::sin (2.0 * ofxtest::kTestPi * freq * t));
    }
    return s;
}

double windowPeakDb (const Signal& s, double fromSec, double toSec)
{
    return ofxtest::peakDb (s, (size_t) ofxtest::samples (fromSec), (size_t) ofxtest::samples (toSec));
}

double firstFiveMs (const Signal& s) { return windowPeakDb (s, kOnset, kOnset + 0.005); }
double tailAt200 (const Signal& s) { return windowPeakDb (s, kOnset + 0.195, kOnset + 0.205); }
} // namespace

OFX_TEST (neutral_settings_are_transparent)
{
    Rig<Plugin> rig;
    const auto in = ofxtest::noise (ofxtest::samples (0.5), 0.3f, 8);
    const auto out = rig.run (in);
    double maxDiff = 0.0;
    for (size_t i = 0; i < in.size(); ++i)
        maxDiff = std::max (maxDiff, (double) std::abs (in[i] - out.l[i]));
    OFX_CHECK (maxDiff < 1.0e-6);
}

OFX_TEST (attack_boost_raises_the_onset_but_not_the_tail)
{
    const auto in = burst (-12.0);
    Rig<Plugin> rig;
    rig.set (ids::attack, 100.0f);
    const auto out = rig.run (in);
    OFX_CHECK (firstFiveMs (out.l) - firstFiveMs (in) >= 3.0);
    OFX_CHECK_NEAR (tailAt200 (out.l), tailAt200 (in), 1.0);
}

OFX_TEST (attack_cut_lowers_the_onset)
{
    const auto in = burst (-12.0);
    Rig<Plugin> rig;
    rig.set (ids::attack, -100.0f);
    const auto out = rig.run (in);
    OFX_CHECK (firstFiveMs (in) - firstFiveMs (out.l) >= 3.0);
}

OFX_TEST (sustain_cut_shortens_the_tail)
{
    const auto in = burst (-12.0);
    Rig<Plugin> rig;
    rig.set (ids::sustain, -100.0f);
    const auto out = rig.run (in);
    OFX_CHECK (tailAt200 (in) - tailAt200 (out.l) >= 6.0);
    // the transient itself is left alone
    OFX_CHECK_NEAR (firstFiveMs (out.l), firstFiveMs (in), 1.0);
}

OFX_TEST (sustain_boost_lengthens_the_tail)
{
    const auto in = burst (-12.0);
    Rig<Plugin> rig;
    rig.set (ids::sustain, 100.0f);
    const auto out = rig.run (in);
    OFX_CHECK (tailAt200 (out.l) - tailAt200 (in) >= 3.0);
}

OFX_TEST (level_independence)
{
    double attackDelta[2], sustainDelta[2];
    int k = 0;
    for (double level : { -30.0, -6.0 })
    {
        const auto in = burst (level);
        {
            Rig<Plugin> rig;
            rig.set (ids::attack, 100.0f);
            attackDelta[k] = firstFiveMs (rig.run (in).l) - firstFiveMs (in);
        }
        {
            Rig<Plugin> rig;
            rig.set (ids::sustain, -100.0f);
            sustainDelta[k] = tailAt200 (rig.run (in).l) - tailAt200 (in);
        }
        ++k;
    }
    OFX_CHECK_NEAR (attackDelta[0], attackDelta[1], 1.0);
    OFX_CHECK_NEAR (sustainDelta[0], sustainDelta[1], 1.0);
}

OFX_TEST (steady_tone_is_left_alone)
{
    Rig<Plugin> rig;
    rig.set (ids::attack, 100.0f);
    rig.set (ids::sustain, 100.0f);
    const auto in = ofxtest::sine (ofxtest::samples (1.0), 220.0, -10.0);
    const auto out = rig.run (in);
    OFX_CHECK_NEAR (ofxtest::peakDbTail (out.l, 0.3), ofxtest::peakDbTail (in, 0.3), 0.5);
}

OFX_TEST (multiband_band_controls_act_on_their_band)
{
    const auto in = burst (-12.0, 1000.0); // 1 kHz is in band 2 (150 Hz .. 1.2 kHz)
    double reference;
    {
        Rig<Plugin> rig; // neutral multiband: the crossover only adds its (allpass) phase shift
        rig.set (ids::mode, (float) kMultiband);
        reference = firstFiveMs (rig.run (in).l);
    }
    {
        Rig<Plugin> rig;
        rig.set (ids::mode, (float) kMultiband);
        rig.set (ids::bandAttack[1], 100.0f);
        const auto out = rig.run (in);
        OFX_CHECK (firstFiveMs (out.l) - reference >= 3.0);
    }
    {
        Rig<Plugin> rig;
        rig.set (ids::mode, (float) kMultiband);
        rig.set (ids::bandAttack[3], 100.0f); // a band the burst does not occupy
        const auto out = rig.run (in);
        OFX_CHECK_NEAR (firstFiveMs (out.l), reference, 1.5);
    }
    {
        Rig<Plugin> rig; // band switched off: its setting has no effect
        rig.set (ids::mode, (float) kMultiband);
        rig.set (ids::bandAttack[1], 100.0f);
        rig.set (ids::bandOn[1], 0.0f);
        const auto out = rig.run (in);
        OFX_CHECK_NEAR (firstFiveMs (out.l), reference, 0.05);
    }
}

OFX_TEST (multiband_is_flat_when_neutral)
{
    Rig<Plugin> rig;
    rig.set (ids::mode, (float) kMultiband);
    for (double f : { 80.0, 400.0, 3000.0, 9000.0 })
    {
        const auto in = ofxtest::sine (ofxtest::samples (0.6), f, -12.0);
        const auto out = rig.run (in);
        OFX_CHECK_NEAR (ofxtest::peakDbTail (out.l, 0.1), ofxtest::peakDbTail (in, 0.1), 0.1);
    }
}

OFX_TEST (guard_limit_keeps_output_below_full_scale)
{
    Rig<Plugin> rig;
    rig.set (ids::guard, (float) kGuardLimit);
    rig.set (ids::outGain, 24.0f);
    const auto out = rig.run (ofxtest::noise (ofxtest::samples (0.5), 0.8f, 3));
    OFX_CHECK (ofxtest::peakLinear (out.l) <= 1.0001);
    Rig<Plugin> clipRig;
    clipRig.set (ids::guard, (float) kGuardClip);
    clipRig.set (ids::outGain, 24.0f);
    const auto clipped = clipRig.run (ofxtest::noise (ofxtest::samples (0.5), 0.8f, 3));
    OFX_CHECK (ofxtest::peakLinear (clipped.l) <= 1.0001);
}

OFX_TEST (listen_attack_only_is_silent_for_steady_signals)
{
    Rig<Plugin> rig;
    rig.set (ids::attack, 100.0f);
    rig.set (ids::listen, (float) kListenAttack);
    const auto out = rig.run (ofxtest::sine (ofxtest::samples (1.0), 500.0, -10.0));
    OFX_CHECK (ofxtest::peakDbTail (out.l, 0.3) < -60.0);

    Rig<Plugin> rig2;
    rig2.set (ids::attack, 100.0f);
    rig2.set (ids::listen, (float) kListenAttack);
    const auto onset = rig2.run (burst (-12.0));
    OFX_CHECK (firstFiveMs (onset.l) > -30.0);
}

OFX_TEST (mix_zero_is_dry)
{
    Rig<Plugin> rig;
    rig.set (ids::attack, 100.0f);
    rig.set (ids::sustain, -100.0f);
    rig.set (ids::mix, 0.0f);
    const auto in = burst (-12.0);
    const auto out = rig.run (in);
    OFX_CHECK (ofxtest::nullDb (out.l, in) < -90.0);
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
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::transientshaper::TransientShaperProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::transientshaper::TransientShaperProcessor>(); }
