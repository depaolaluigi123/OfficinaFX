#include <ofx/test/ProcessorTests.h>

#include <PseudoStereoIds.h>
#include <PseudoStereoProcessor.h>

using namespace ofx::pseudostereo;
using ofxtest::Rig;
using ofxtest::Signal;

namespace
{
using Plugin = PseudoStereoProcessor;

Signal midOf (const Rig<Plugin>::Stereo& o)
{
    Signal m (o.l.size());
    for (size_t i = 0; i < m.size(); ++i)
        m[i] = 0.5f * (o.l[i] + o.r[i]);
    return m;
}

double correlationTail (const Rig<Plugin>::Stereo& o)
{
    double ll = 0, rr = 0, lr = 0;
    for (size_t i = o.l.size() / 2; i < o.l.size(); ++i)
    {
        ll += (double) o.l[i] * o.l[i];
        rr += (double) o.r[i] * o.r[i];
        lr += (double) o.l[i] * o.r[i];
    }
    return lr / std::sqrt (ll * rr);
}
} // namespace

OFX_TEST (mono_sum_equals_input_in_every_mode)
{
    const int n = ofxtest::samples (1.0);
    const auto in = ofxtest::noise (n, 0.3f, 4);
    for (int mode : { (int) kComb, (int) kBandSplit, (int) kCombBandSplit })
    {
        Rig<Plugin> rig;
        rig.set (ids::mode, (float) mode);
        rig.set (ids::spread, 100.0f);
        rig.set (ids::sweeps, 50.0f);
        rig.set (ids::xFeed, 50.0f);
        const auto out = rig.run (in);
        OFX_CHECK (ofxtest::nullDb (midOf (out), in) < -80.0);
    }
}

OFX_TEST (spread_decorrelates_noise)
{
    Rig<Plugin> rig;
    rig.set (ids::spread, 100.0f);
    const auto out = rig.run (ofxtest::noise (ofxtest::samples (1.0), 0.3f, 9));
    OFX_CHECK (correlationTail (out) < 0.9);
}

OFX_TEST (spread_zero_is_a_dual_mono_null)
{
    Rig<Plugin> rig;
    rig.set (ids::spread, 0.0f);
    const auto in = ofxtest::noise (ofxtest::samples (0.5), 0.3f, 2);
    const auto out = rig.run (in);
    const size_t from = in.size() / 2;
    OFX_CHECK (ofxtest::nullDb (Signal (out.l.begin() + (long) from, out.l.end()), Signal (in.begin() + (long) from, in.end())) < -110.0);
    OFX_CHECK (ofxtest::nullDb (Signal (out.l.begin() + (long) from, out.l.end()), Signal (out.r.begin() + (long) from, out.r.end())) < -110.0);
}

OFX_TEST (split_sends_lows_and_highs_to_opposite_sides)
{
    // Split, spread 100 %, no low-frequency protection, shape 0 (LR4 at 500 Hz): S = LP - HP, L = x + S, R = x - S.
    // At 100 Hz (f/fc = 0.2) |LP| ~ 1 and |HP| = 0.2^4 = -28 dB, LP phase ~ -33 deg, so
    // |L| / |R| = |1 + e^-j33| / |1 - e^-j33| = 1.92 / 0.57 = +10.5 dB; at 5 kHz the roles swap. Require > 6 dB.
    const int n = ofxtest::samples (1.0);
    auto rms = [] (const Signal& s) { return ofxtest::rmsDb (s, s.size() / 2); };
    for (double f : { 100.0, 5000.0 })
    {
        Rig<Plugin> rig;
        rig.set (ids::mode, (float) kBandSplit);
        rig.set (ids::spread, 100.0f);
        rig.set (ids::lfSpread, 0.0f);
        rig.set (ids::shape, 0.0f);
        rig.set (ids::centerFreq, 500.0f);
        const auto out = rig.run (ofxtest::sine (n, f, -12.0));
        const double diff = rms (out.l) - rms (out.r);
        OFX_CHECK (f < 1000.0 ? diff > 6.0 : diff < -6.0);
    }
}

OFX_TEST (low_frequency_protection_centres_the_lows)
{
    const int n = ofxtest::samples (1.0);
    const auto in = ofxtest::sine (n, 40.0, -12.0);
    Rig<Plugin> keep, open;
    keep.set (ids::spread, 100.0f);
    keep.set (ids::lfSpread, 100.0f);
    open.set (ids::spread, 100.0f);
    open.set (ids::lfSpread, 0.0f);
    auto sideRms = [] (const Rig<Plugin>::Stereo& o) {
        Signal s (o.l.size() / 2);
        for (size_t i = 0; i < s.size(); ++i)
            s[i] = 0.5f * (o.l[i + s.size()] - o.r[i + s.size()]);
        return ofxtest::rmsDb (s);
    };
    // Protection subtracts a 2nd-order 300 Hz Butterworth low-pass H: |1 - H(40 Hz)| ~ sqrt(2) * 40/300 = 0.19 = -14.5 dB.
    // (A first draft of this test required 20 dB: that ignored the phase of H, so the expected value was wrong.) Require > 12 dB.
    OFX_CHECK (sideRms (open.run (in)) - sideRms (keep.run (in)) > 12.0);
}

OFX_TEST (swap_invert_rotation)
{
    const int n = ofxtest::samples (0.5);
    const auto in = ofxtest::sine (n, 1000.0, -12.0);
    {
        Rig<Plugin> rig; // rotation +45 on a centred signal: L = M(cos - sin) = 0
        rig.set (ids::spread, 0.0f);
        rig.set (ids::rotation, 45.0f);
        const auto out = rig.run (in);
        OFX_CHECK (ofxtest::peakDbTail (out.l, 0.2) < -100.0);
    }
    {
        Rig<Plugin> rig;
        rig.set (ids::spread, 0.0f);
        rig.set (ids::invR, 1.0f);
        const auto out = rig.run (in);
        Signal neg (out.r);
        for (auto& v : neg) v = -v;
        const long from = (long) out.l.size() / 2; // the spread control is smoothed (10 ms)
        OFX_CHECK (ofxtest::nullDb (Signal (out.l.begin() + from, out.l.end()), Signal (neg.begin() + from, neg.end())) < -110.0);
    }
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
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::pseudostereo::PseudoStereoProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::pseudostereo::PseudoStereoProcessor>(); }
