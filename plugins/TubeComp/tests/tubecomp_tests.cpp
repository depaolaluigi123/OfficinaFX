// Tests of Officina Tube Comp (see plugins/TubeComp/SPEC.md). Run by CTest at 44.1 and 96 kHz.
#include <ofx/test/ProcessorTests.h>

#include <TubeCompEngine.h>
#include <TubeCompIds.h>
#include <TubeCompProcessor.h>

using namespace ofx::tubecomp;
using ofxtest::Rig;
using ofxtest::Signal;

namespace
{
using Plugin = TubeCompProcessor;

double steadyOut (Rig<Plugin>& rig, double levelDb, double freq = 1000.0)
{
    const auto out = rig.run (ofxtest::sine (ofxtest::samples (1.5), freq, levelDb));
    return ofxtest::peakDbTail (out.l, 0.2);
}

/** Seconds after a loud burst until the reduction has fallen below 3 dB (probe tone method). */
double recoveryTime (int timeConstant)
{
    Rig<Plugin> rig;
    rig.set (ids::thresholdL, 5.0f); // -15 dB
    rig.set (ids::timeConstantL, (float) timeConstant);
    const double fs = ofxtest::sampleRate();
    const int nb = ofxtest::samples (1.0), np = ofxtest::samples (12.0);
    const Signal in = ofxtest::concat ({ ofxtest::sine (nb, 220.0, -3.0, fs), ofxtest::sine (np, 220.0, -70.0, fs) });
    const auto out = rig.run (in);
    const int win = ofxtest::samples (0.05);
    for (int k = 0; k * win < np - win; ++k)
    {
        const size_t from = (size_t) (nb + k * win);
        if (-70.0 - ofxtest::peakDb (out.l, from, from + (size_t) win) <= 3.0)
            return (double) (k * win) / fs;
    }
    return 12.0;
}
} // namespace

OFX_TEST (effective_ratio_increases_with_level)
{
    // threshold knob 5 = -15 dB
    auto levelOut = [] (double level)
    {
        Rig<Plugin> rig;
        rig.set (ids::thresholdL, 5.0f);
        rig.set (ids::timeConstantL, 1.0f);
        return steadyOut (rig, level);
    };
    const double slopeNear = (levelOut (-15.0 + 4.0) - levelOut (-15.0 + 2.0)) / 2.0;   // around +3 dB
    const double slopeFar = (levelOut (-15.0 + 16.0) - levelOut (-15.0 + 14.0)) / 2.0; // around +15 dB
    std::printf ("    output slope: %.3f near threshold, %.3f far above\n", slopeNear, slopeFar);
    OFX_CHECK (slopeNear > slopeFar + 0.15);
    OFX_CHECK (slopeFar > 0.0 && slopeFar < 0.3);
}

OFX_TEST (curve_is_flat_below_the_knee_and_monotonic)
{
    OFX_CHECK (Engine::gainReduction (-6.0, 10.0) == 0.0);
    double last = 0.0;
    for (double d = -5.0; d < 30.0; d += 0.25)
    {
        const double gr = Engine::gainReduction (d, 10.0);
        OFX_CHECK (gr >= last - 1.0e-12);
        last = gr;
    }
    // far above the knee: GR = e*(1 - 1/r) with r = 1 + e/3
    OFX_CHECK_NEAR (Engine::gainReduction (12.0, 10.0), 12.0 * (1.0 - 1.0 / 5.0), 1.0e-9);
}

OFX_TEST (mid_side_mode_compresses_the_side_independently)
{
    const int n = ofxtest::samples (1.5);
    const auto tone = ofxtest::sine (n, 1000.0, -6.0);
    Signal neg (tone.size());
    for (size_t i = 0; i < tone.size(); ++i)
        neg[i] = -tone[i];
    auto setup = [] (Rig<Plugin>& rig)
    {
        rig.set (ids::link, (float) kMidSide);
        rig.set (ids::thresholdL, 0.0f); // mid: no reduction
        rig.set (ids::thresholdR, 8.0f); // side: -24 dB threshold
        rig.set (ids::timeConstantR, 1.0f);
    };
    {
        Rig<Plugin> rig; // pure mid
        setup (rig);
        const auto out = rig.run (tone, tone);
        OFX_CHECK_NEAR (ofxtest::peakDbTail (out.l, 0.2), -6.0, 0.2);
    }
    {
        Rig<Plugin> rig; // pure side
        setup (rig);
        const auto out = rig.run (tone, neg);
        OFX_CHECK (ofxtest::peakDbTail (out.l, 0.2) < -12.0);
    }
    {
        // mid compressed, side tone untouched
        Rig<Plugin> rig;
        rig.set (ids::link, (float) kMidSide);
        rig.set (ids::thresholdL, 8.0f);
        rig.set (ids::thresholdR, 0.0f);
        rig.set (ids::timeConstantL, 1.0f);
        const auto mid = ofxtest::sine (n, 1000.0, -6.0), side = ofxtest::sine (n, 3000.0, -30.0);
        Signal l (mid.size()), r (mid.size());
        for (size_t i = 0; i < mid.size(); ++i)
        {
            l[i] = mid[i] + side[i];
            r[i] = mid[i] - side[i];
        }
        const auto out = rig.run (l, r);
        Signal m (mid.size()), s (mid.size());
        for (size_t i = 0; i < mid.size(); ++i)
        {
            m[i] = 0.5f * (out.l[i] + out.r[i]);
            s[i] = 0.5f * (out.l[i] - out.r[i]);
        }
        OFX_CHECK (ofxtest::peakDbTail (m, 0.2) < -12.0);
        OFX_CHECK_NEAR (ofxtest::peakDbTail (s, 0.2), -30.0, 0.2);
    }
}

OFX_TEST (left_right_mode_is_independent_and_linked_mode_is_not)
{
    const int n = ofxtest::samples (1.2);
    const auto loud = ofxtest::sine (n, 1000.0, -4.0), quiet = ofxtest::sine (n, 1000.0, -40.0);
    double right[2];
    for (int link : { kLeftRight, kLinked })
    {
        Rig<Plugin> rig;
        rig.set (ids::link, (float) link);
        rig.set (ids::thresholdL, 6.0f);
        rig.set (ids::thresholdR, 6.0f);
        rig.set (ids::timeConstantL, 1.0f);
        rig.set (ids::timeConstantR, 1.0f);
        right[link == kLeftRight ? 0 : 1] = ofxtest::peakDbTail (rig.run (loud, quiet).r, 0.2);
    }
    OFX_CHECK_NEAR (right[0], -40.0, 0.2);
    OFX_CHECK (right[1] < -44.0);
}

OFX_TEST (time_constants_have_increasing_recovery_times)
{
    const double t1 = recoveryTime (1), t3 = recoveryTime (3), t6 = recoveryTime (6);
    std::printf ("    recovery to 3 dB: tc1 %.2f s, tc3 %.2f s, tc6 %.2f s\n", t1, t3, t6);
    OFX_CHECK (t1 < t3);
    OFX_CHECK (t3 < t6);
}

OFX_TEST (glue_reduces_a_little_more_than_clean)
{
    double out[2];
    for (int ch : { kClean, kGlue })
    {
        Rig<Plugin> rig;
        rig.set (ids::thresholdL, 5.0f);
        rig.set (ids::character, (float) ch);
        out[ch] = steadyOut (rig, -12.0);
    }
    OFX_CHECK (out[kGlue] < out[kClean] + 1.0 && std::abs (out[kGlue] - out[kClean]) < 6.0);
}

OFX_TEST (drive_is_bounded_and_mix_zero_is_dry)
{
    {
        Rig<Plugin> rig;
        rig.set (ids::drive, 100.0f);
        const auto out = rig.run (ofxtest::sine (ofxtest::samples (0.5), 1000.0, -3.0));
        OFX_CHECK (ofxtest::isBounded (out.l, 2.0f));
        OFX_CHECK (ofxtest::peakDbTail (out.l, 0.2) < 0.0);
    }
    Rig<Plugin> rig;
    rig.set (ids::mix, 0.0f);
    rig.set (ids::thresholdL, 9.0f);
    const auto in = ofxtest::noise (ofxtest::samples (0.4), 0.4f, 5);
    const auto out = rig.run (in);
    double maxDiff = 0.0;
    for (size_t i = 0; i < in.size(); ++i)
        maxDiff = std::max (maxDiff, (double) std::abs (in[i] - out.l[i]));
    OFX_CHECK (maxDiff < 1.0e-6);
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
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::tubecomp::TubeCompProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::tubecomp::TubeCompProcessor>(); }
