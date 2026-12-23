#include <ofx/test/ProcessorTests.h>

#include <StereoWidthIds.h>
#include <StereoWidthProcessor.h>

using namespace ofx::stereowidth;
using ofxtest::Rig;
using ofxtest::Signal;

namespace
{
using Plugin = StereoWidthProcessor;

Signal side (const Signal& l, const Signal& r, size_t from)
{
    Signal s (l.size() - from);
    for (size_t i = from; i < l.size(); ++i)
        s[i - from] = 0.5f * (l[i] - r[i]);
    return s;
}
} // namespace

OFX_TEST (defaults_are_a_null)
{
    Rig<Plugin> rig;
    const auto inL = ofxtest::noise (ofxtest::samples (0.5), 0.5f, 1), inR = ofxtest::noise (ofxtest::samples (0.5), 0.5f, 2);
    const auto out = rig.run (inL, inR);
    OFX_CHECK (ofxtest::nullDb (out.l, inL) < -110.0);
    OFX_CHECK (ofxtest::nullDb (out.r, inR) < -110.0);
}

OFX_TEST (width_zero_gives_identical_channels)
{
    Rig<Plugin> rig;
    rig.set (ids::width, 0.0f);
    const auto out = rig.run (ofxtest::noise (ofxtest::samples (0.5), 0.5f, 1), ofxtest::noise (ofxtest::samples (0.5), 0.5f, 2));
    // the width control is smoothed (10 ms): compare after it has settled
    const size_t from = out.l.size() / 2;
    OFX_CHECK (ofxtest::nullDb (Signal (out.l.begin() + (long) from, out.l.end()), Signal (out.r.begin() + (long) from, out.r.end())) < -110.0);
}

OFX_TEST (ms_encode_decode_is_a_null)
{
    const int n = ofxtest::samples (0.5);
    const auto inL = ofxtest::noise (n, 0.5f, 1), inR = ofxtest::noise (n, 0.5f, 2);
    Rig<Plugin> enc, dec;
    enc.set (ids::outputFormat, (float) kMS);
    dec.set (ids::inputFormat, (float) kMS);
    const auto ms = enc.run (inL, inR);
    const auto back = dec.run (ms.l, ms.r);
    OFX_CHECK (ofxtest::nullDb (back.l, inL) < -110.0);
    OFX_CHECK (ofxtest::nullDb (back.r, inR) < -110.0);
}

OFX_TEST (mono_below_removes_low_side_content)
{
    // 8th-order Butterworth high-pass on the side at 150 Hz: |H(60 Hz)| = 0.4^8 / sqrt(1 + 0.4^16) = -63.7 dB. Spec asks >= 40 dB.
    const int n = ofxtest::samples (1.0);
    const auto s60 = ofxtest::sine (n, 60.0, -6.0);
    Signal neg (s60);
    for (auto& v : neg) v = -v;
    Rig<Plugin> rig;
    rig.set (ids::monoBelow, 150.0f);
    const auto out = rig.run (s60, neg);
    const auto sOut = side (out.l, out.r, (size_t) n / 2);
    const auto sIn = side (s60, neg, (size_t) n / 2);
    OFX_CHECK (ofxtest::rmsDb (sIn) - ofxtest::rmsDb (sOut) >= 40.0);

    const auto s1k = ofxtest::sine (n, 1000.0, -6.0);
    Signal neg1k (s1k);
    for (auto& v : neg1k) v = -v;
    Rig<Plugin> rig2;
    rig2.set (ids::monoBelow, 150.0f);
    const auto o2 = rig2.run (s1k, neg1k);
    OFX_CHECK_NEAR (ofxtest::rmsDb (side (o2.l, o2.r, (size_t) n / 2)) - ofxtest::rmsDb (side (s1k, neg1k, (size_t) n / 2)), 0.0, 0.05);
}

OFX_TEST (low_width_boosts_low_side_only)
{
    // Side + (k-1) * LP(side), k = 2: +6.0 dB (to within the LP phase lag: |1 + e^-j10deg| = 5.99 dB) at 50 Hz, ~0 dB at 5 kHz.
    const int n = ofxtest::samples (1.0);
    for (double f : { 50.0, 5000.0 })
    {
        const auto s = ofxtest::sine (n, f, -12.0);
        Signal neg (s);
        for (auto& v : neg) v = -v;
        Rig<Plugin> rig;
        rig.set (ids::mode, (float) kModeLowWidth);
        rig.set (ids::shuffle, 200.0f);
        rig.set (ids::shuffleFreq, 400.0f);
        const auto out = rig.run (s, neg);
        const double gainDb = ofxtest::rmsDb (side (out.l, out.r, (size_t) n / 2)) - ofxtest::rmsDb (side (s, neg, (size_t) n / 2));
        OFX_CHECK_NEAR (gainDb, f < 100.0 ? 6.0 : 0.0, 0.1);
    }
}

OFX_TEST (haas_spread_keeps_mid_and_decorrelates)
{
    const int n = ofxtest::samples (1.0);
    const auto in = ofxtest::noise (n, 0.3f, 7);
    Rig<Plugin> rig;
    rig.set (ids::mode, (float) kHaasSpread);
    rig.set (ids::mix, 100.0f);
    rig.set (ids::spreadLow, 100.0f);
    rig.set (ids::spreadMid, 100.0f);
    rig.set (ids::spreadHigh, 100.0f);
    const auto out = rig.run (in);
    Signal mid (in.size());
    for (size_t i = 0; i < in.size(); ++i)
        mid[i] = 0.5f * (out.l[i] + out.r[i]);
    OFX_CHECK (ofxtest::nullDb (mid, in) < -80.0);
    double ll = 0, rr = 0, lr = 0;
    for (size_t i = in.size() / 2; i < in.size(); ++i)
    {
        ll += (double) out.l[i] * out.l[i];
        rr += (double) out.r[i] * out.r[i];
        lr += (double) out.l[i] * out.r[i];
    }
    OFX_CHECK (lr / std::sqrt (ll * rr) < 0.9);
}

OFX_TEST (rotation_and_asymmetry_move_the_centre)
{
    const int n = ofxtest::samples (0.5);
    const auto in = ofxtest::sine (n, 1000.0, -12.0);
    {
        Rig<Plugin> rig; // rotation +45: mono centre content goes to R only (M cos - S sin = 0 on L)
        rig.set (ids::rotation, 45.0f);
        const auto out = rig.run (in);
        OFX_CHECK (ofxtest::peakDbTail (out.l, 0.2) < -100.0);
        OFX_CHECK_NEAR (ofxtest::peakDbTail (out.r, 0.2) - ofxtest::peakDbTail (in, 0.2), 3.0103, 0.05);
    }
    {
        Rig<Plugin> rig; // asymmetry +100 on a mono source: L = M(1+a)/(1+|a|) = M, R = M(1-a)/(1+|a|) = 0
        rig.set (ids::asymmetry, 100.0f);
        const auto out = rig.run (in);
        OFX_CHECK (ofxtest::peakDbTail (out.r, 0.2) < -100.0);
        OFX_CHECK_NEAR (ofxtest::peakDbTail (out.l, 0.2), ofxtest::peakDbTail (in, 0.2), 0.05);
    }
}

OFX_TEST (swap_and_invert)
{
    const int n = ofxtest::samples (0.3);
    const auto a = ofxtest::sine (n, 500.0, -12.0), b = ofxtest::noise (n, 0.2f, 3);
    Rig<Plugin> rig;
    rig.set (ids::swapLR, 1.0f);
    rig.set (ids::invL, 1.0f);
    const auto out = rig.run (a, b); // invert L, then swap: outL = R, outR = -L
    Signal na (a);
    for (auto& v : na) v = -v;
    OFX_CHECK (ofxtest::nullDb (out.l, b) < -110.0);
    OFX_CHECK (ofxtest::nullDb (out.r, na) < -110.0);
}

OFX_TEST (mid_and_side_mute)
{
    const int n = ofxtest::samples (0.5);
    const auto inL = ofxtest::noise (n, 0.5f, 1), inR = ofxtest::noise (n, 0.5f, 2);
    const size_t from = (size_t) n / 2; // the mute is smoothed (10 ms): compare after it has settled
    auto tail = [from] (const Signal& s) { return Signal (s.begin() + (long) from, s.end()); };

    Rig<Plugin> midOff;
    midOff.set (ids::midMute, 1.0f);
    const auto a = midOff.run (inL, inR); // only the side is left: L == -R
    Signal negR (a.r);
    for (auto& v : negR) v = -v;
    OFX_CHECK (ofxtest::nullDb (tail (a.l), tail (negR)) < -110.0);

    Rig<Plugin> sideOff;
    sideOff.set (ids::sideMute, 1.0f);
    const auto b = sideOff.run (inL, inR); // only the mid is left: L == R
    OFX_CHECK (ofxtest::nullDb (tail (b.l), tail (b.r)) < -110.0);
}

OFX_TEST (side_gain_reaches_minus_50_db)
{
    const int n = ofxtest::samples (0.5);
    const auto inL = ofxtest::noise (n, 0.5f, 1), inR = ofxtest::noise (n, 0.5f, 2);
    Rig<Plugin> rig;
    rig.set (ids::sideGain, -50.0f);
    const auto out = rig.run (inL, inR);
    const size_t from = (size_t) n / 2;
    OFX_CHECK_NEAR (ofxtest::rmsDb (side (out.l, out.r, from)) - ofxtest::rmsDb (side (inL, inR, from)), -50.0, 0.1);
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
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::stereowidth::StereoWidthProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::stereowidth::StereoWidthProcessor>(); }
