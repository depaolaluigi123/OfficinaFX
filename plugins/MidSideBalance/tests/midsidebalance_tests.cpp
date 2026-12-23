#include <ofx/test/ProcessorTests.h>

#include <MidSideBalanceIds.h>
#include <MidSideBalanceProcessor.h>

using namespace ofx::midsidebalance;
using ofxtest::Rig;
using ofxtest::Signal;

namespace
{
using Plugin = MidSideBalanceProcessor;

Signal tail (const Signal& s) { return Signal (s.begin() + (long) (s.size() / 2), s.end()); }

Signal sideOf (const Rig<Plugin>::Stereo& o)
{
    Signal s (o.l.size());
    for (size_t i = 0; i < s.size(); ++i)
        s[i] = 0.5f * (o.l[i] - o.r[i]);
    return s;
}
Signal midOf (const Rig<Plugin>::Stereo& o)
{
    Signal s (o.l.size());
    for (size_t i = 0; i < s.size(); ++i)
        s[i] = 0.5f * (o.l[i] + o.r[i]);
    return s;
}
} // namespace

OFX_TEST (defaults_are_a_null)
{
    Rig<Plugin> rig;
    const int n = ofxtest::samples (0.5);
    const auto inL = ofxtest::noise (n, 0.5f, 1), inR = ofxtest::noise (n, 0.5f, 2);
    const auto out = rig.run (inL, inR);
    OFX_CHECK (ofxtest::nullDb (out.l, inL) < -110.0);
    OFX_CHECK (ofxtest::nullDb (out.r, inR) < -110.0);
}

OFX_TEST (centre_minus_infinity_removes_a_mono_signal)
{
    Rig<Plugin> rig;
    rig.set (ids::center, -100.0f);
    const auto in = ofxtest::noise (ofxtest::samples (0.5), 0.5f, 3);
    const auto out = rig.run (in);
    OFX_CHECK (ofxtest::rmsDb (in) - ofxtest::rmsDb (tail (out.l)) >= 60.0);
    OFX_CHECK (ofxtest::rmsDb (in) - ofxtest::rmsDb (tail (out.r)) >= 60.0);
}

OFX_TEST (sides_minus_infinity_collapses_to_mono)
{
    Rig<Plugin> rig;
    rig.set (ids::sides, -100.0f);
    const auto out = rig.run (ofxtest::noise (ofxtest::samples (0.5), 0.5f, 1), ofxtest::noise (ofxtest::samples (0.5), 0.5f, 2));
    OFX_CHECK (ofxtest::nullDb (tail (out.l), tail (out.r)) < -110.0);
}

OFX_TEST (low_minus_100_removes_low_side_content)
{
    // Side-only 50 Hz, low = -100: the side low band gets gain 0, leaving the mid and high bands of the 4th-order
    // Linkwitz-Riley split at 150 Hz: the high-pass slope at 50 Hz is (50/150)^4 = -38.2 dB. Require >= 35 dB.
    const int n = ofxtest::samples (1.0);
    const auto a = ofxtest::sine (n, 50.0, -6.0);
    Signal neg (a);
    for (auto& v : neg) v = -v;
    Rig<Plugin> rig;
    rig.set (ids::low, -100.0f);
    const auto out = rig.run (a, neg);
    OFX_CHECK (ofxtest::rmsDb (tail (a)) - ofxtest::rmsDb (tail (sideOf (out))) >= 35.0);
    // the same band in the centre is left alone (gain 1, the crossover only adds an allpass phase)
    Rig<Plugin> rig2;
    rig2.set (ids::low, -100.0f);
    const auto o2 = rig2.run (a);
    OFX_CHECK_NEAR (ofxtest::rmsDb (tail (midOf (o2))) - ofxtest::rmsDb (tail (a)), 0.0, 0.1);
}

OFX_TEST (low_plus_100_makes_lows_follow_the_side_gain)
{
    // sides -inf, low +100: a 50 Hz mono signal loses its low band, i.e. only the high-pass slope remains (-38.2 dB).
    const int n = ofxtest::samples (1.0);
    const auto a = ofxtest::sine (n, 50.0, -6.0);
    Rig<Plugin> rig;
    rig.set (ids::sides, -100.0f);
    rig.set (ids::low, 100.0f);
    const auto out = rig.run (a);
    OFX_CHECK (ofxtest::rmsDb (tail (a)) - ofxtest::rmsDb (tail (out.l)) >= 35.0);
}

OFX_TEST (punch_pulls_back_sustain_and_removes_side_during_transients)
{
    const int n = ofxtest::samples (1.0);
    {
        // steady state: both followers agree, transient amount ~ 0, so mid gain = 1 - 0.5 * punch = -6.02 dB, sides unchanged
        const auto a = ofxtest::sine (n, 1000.0, -12.0), b = ofxtest::sine (n, 1000.0, -18.0, ofxtest::sampleRate(), 1.0);
        Rig<Plugin> off, on;
        on.set (ids::punch, 100.0f);
        const auto o0 = off.run (a, b), o1 = on.run (a, b);
        OFX_CHECK_NEAR (ofxtest::rmsDb (tail (midOf (o1))) - ofxtest::rmsDb (tail (midOf (o0))), -6.02, 0.3);
        OFX_CHECK_NEAR (ofxtest::rmsDb (tail (sideOf (o1))) - ofxtest::rmsDb (tail (sideOf (o0))), 0.0, 0.3);
    }
    {
        // a burst of uncorrelated noise after silence: during its first 5 ms the fast follower leads the slow one
        // (transient amount >= 0.5 on average, so the side gain 1 - t averages <= 0.5 = -6 dB). Require >= 6 dB reduction.
        const int pre = ofxtest::samples (0.2), len = ofxtest::samples (0.3), win = ofxtest::samples (0.005);
        const auto nl = ofxtest::noise (len, 0.5f, 5), nr = ofxtest::noise (len, 0.5f, 6);
        const auto z = ofxtest::silence (pre);
        const auto inL = ofxtest::concat ({ z, nl }), inR = ofxtest::concat ({ z, nr });
        Rig<Plugin> off, on;
        on.set (ids::punch, 100.0f);
        const auto o0 = off.run (inL, inR), o1 = on.run (inL, inR);
        const auto s0 = sideOf (o0), s1 = sideOf (o1);
        const double d = ofxtest::rmsDb (s0, (size_t) pre, (size_t) (pre + win)) - ofxtest::rmsDb (s1, (size_t) pre, (size_t) (pre + win));
        OFX_CHECK (d >= 6.0);
    }
}

OFX_TEST (master_gain)
{
    Rig<Plugin> rig;
    rig.set (ids::masterGain, 6.0f);
    const auto in = ofxtest::sine (ofxtest::samples (0.5), 1000.0, -20.0);
    const auto out = rig.run (in);
    OFX_CHECK_NEAR (ofxtest::peakDbTail (out.l, 0.2) - ofxtest::peakDbTail (in, 0.2), 6.0, 0.1);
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
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::midsidebalance::MidSideBalanceProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::midsidebalance::MidSideBalanceProcessor>(); }
