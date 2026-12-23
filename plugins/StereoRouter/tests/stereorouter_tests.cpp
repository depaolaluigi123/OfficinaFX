#include <ofx/test/ProcessorTests.h>

#include <StereoRouterIds.h>
#include <StereoRouterProcessor.h>

using namespace ofx::stereoRouter;
using ofxtest::Rig;
using ofxtest::Signal;

namespace
{
using Plugin = StereoRouterProcessor;

// second half of a signal: the 20 ms smoothing has long settled
Signal tail (const Signal& s)
{
    return Signal (s.begin() + (long) (s.size() / 2), s.end());
}

void setRouting (Rig<Plugin>& rig, float ll, float lr, float rl, float rr)
{
    rig.set (ids::leftToLeft, ll);
    rig.set (ids::leftToRight, lr);
    rig.set (ids::rightToLeft, rl);
    rig.set (ids::rightToRight, rr);
}

double maxStep (const Signal& s)
{
    double m = 0.0;
    for (size_t i = 1; i < s.size(); ++i)
        m = std::max (m, (double) std::abs (s[i] - s[i - 1]));
    return m;
}
} // namespace

OFX_TEST (defaults_are_an_exact_null)
{
    Rig<Plugin> rig;
    const auto inL = ofxtest::noise (ofxtest::samples (0.5), 0.5f, 1), inR = ofxtest::noise (ofxtest::samples (0.5), 0.5f, 2);
    const auto out = rig.run (inL, inR);
    bool exact = true;
    for (size_t i = 0; i < inL.size(); ++i)
        exact = exact && ofxtest::sampleNear (out.l[i], inL[i]) && ofxtest::sampleNear (out.r[i], inR[i]);
    OFX_CHECK (exact && "default settings must not change the signal");
}

OFX_TEST (each_path_carries_its_input_to_its_output)
{
    const int n = ofxtest::samples (1.0);
    const auto inL = ofxtest::sine (n, 440.0, -6.0), inR = ofxtest::sine (n, 1000.0, -12.0);
    for (int path = 0; path < 4; ++path)
    {
        Rig<Plugin> rig;
        setRouting (rig, path == 0 ? 100.0f : 0.0f, path == 1 ? 100.0f : 0.0f, path == 2 ? 100.0f : 0.0f,
                    path == 3 ? 100.0f : 0.0f);
        const auto out = rig.run (inL, inR);
        const Signal& src = path < 2 ? inL : inR;
        const bool toLeft = path == 0 || path == 2;
        const auto& hit = toLeft ? out.l : out.r;
        const auto& miss = toLeft ? out.r : out.l;
        OFX_CHECK (ofxtest::nullDb (tail (hit), tail (src)) < -100.0);
        OFX_CHECK (ofxtest::peakDbTail (miss, 0.3) < -100.0);
    }
}

OFX_TEST (half_level_is_minus_six_db)
{
    const int n = ofxtest::samples (1.0);
    const auto inL = ofxtest::sine (n, 440.0, -6.0), inR = ofxtest::sine (n, 1000.0, -12.0);
    Rig<Plugin> rig;
    setRouting (rig, 50.0f, 50.0f, 50.0f, 50.0f);
    const auto out = rig.run (inL, inR);
    Signal expected (inL.size());
    for (size_t i = 0; i < inL.size(); ++i)
        expected[i] = 0.5f * (inL[i] + inR[i]);
    OFX_CHECK (ofxtest::nullDb (tail (out.l), tail (expected)) < -100.0);
    OFX_CHECK (ofxtest::nullDb (tail (out.r), tail (expected)) < -100.0);
}

OFX_TEST (swap_channels)
{
    const int n = ofxtest::samples (1.0);
    const auto inL = ofxtest::sine (n, 440.0, -6.0), inR = ofxtest::noise (n, 0.3f, 3);
    Rig<Plugin> rig;
    setRouting (rig, 0.0f, 100.0f, 100.0f, 0.0f);
    const auto out = rig.run (inL, inR);
    OFX_CHECK (ofxtest::nullDb (tail (out.l), tail (inR)) < -100.0);
    OFX_CHECK (ofxtest::nullDb (tail (out.r), tail (inL)) < -100.0);
}

OFX_TEST (invert_each_output)
{
    const int n = ofxtest::samples (1.0);
    const auto inL = ofxtest::sine (n, 440.0, -6.0), inR = ofxtest::noise (n, 0.3f, 3);
    for (int which = 0; which < 2; ++which)
    {
        Rig<Plugin> rig;
        rig.set (which == 0 ? ids::invertLeft : ids::invertRight, 1.0f);
        const auto out = rig.run (inL, inR);
        Signal negL (inL), negR (inR);
        for (auto& v : negL) v = -v;
        for (auto& v : negR) v = -v;
        OFX_CHECK (ofxtest::nullDb (tail (out.l), tail (which == 0 ? negL : inL)) < -100.0);
        OFX_CHECK (ofxtest::nullDb (tail (out.r), tail (which == 1 ? negR : inR)) < -100.0);
    }
}

OFX_TEST (thirty_percent_is_minus_10_46_db)
{
    const int n = ofxtest::samples (1.0);
    const auto in = ofxtest::sine (n, 440.0, -6.0);
    Rig<Plugin> rig;
    setRouting (rig, 30.0f, 0.0f, 0.0f, 30.0f);
    const auto out = rig.run (in);
    OFX_CHECK_NEAR (ofxtest::peakDbTail (out.l, 0.3) - ofxtest::peakDbTail (in, 0.3), -10.4576, 0.02);
    OFX_CHECK_NEAR (ofxtest::peakDbTail (out.r, 0.3) - ofxtest::peakDbTail (in, 0.3), -10.4576, 0.02);
}

OFX_TEST (output_gain)
{
    const int n = ofxtest::samples (1.0);
    const auto in = ofxtest::sine (n, 440.0, -20.0);
    for (float db : { -24.0f, -6.0f, 12.0f })
    {
        Rig<Plugin> rig;
        rig.set (ids::outGain, db);
        const auto out = rig.run (in);
        OFX_CHECK_NEAR (ofxtest::peakDbTail (out.l, 0.3) - ofxtest::peakDbTail (in, 0.3), (double) db, 0.02);
        OFX_CHECK_NEAR (ofxtest::peakDbTail (out.r, 0.3) - ofxtest::peakDbTail (in, 0.3), (double) db, 0.02);
    }
}

OFX_TEST (output_is_limited_for_safety)
{
    Rig<Plugin> rig;
    rig.set (ids::outGain, 12.0f);
    setRouting (rig, 100.0f, 100.0f, 100.0f, 100.0f);
    const auto out = rig.run (ofxtest::constant (ofxtest::samples (0.5), 30.0f));
    OFX_CHECK (ofxtest::peakLinear (out.l) <= 32.0 && ofxtest::peakLinear (out.r) <= 32.0);
    OFX_CHECK (ofxtest::peakDbTail (out.l, 0.1) > 29.0);
}

OFX_TEST (level_jumps_do_not_click)
{
    const int n = ofxtest::samples (0.5);
    const auto in = ofxtest::sine (n, 100.0, -6.0);
    const double natural = maxStep (in);
    {
        Rig<Plugin> rig;
        setRouting (rig, 0.0f, 100.0f, 100.0f, 0.0f); // 100 -> 0 and 0 -> 100 at once
        const auto out = rig.run (in, ofxtest::sine (n, 150.0, -6.0));
        OFX_CHECK (maxStep (out.l) < natural * 1.2 + 0.005);
        OFX_CHECK (maxStep (out.r) < natural * 1.2 + 0.005);
    }
    {
        Rig<Plugin> rig;
        rig.set (ids::outGain, -24.0f);
        const auto out = rig.run (in);
        OFX_CHECK (maxStep (out.l) < natural + 0.005);
    }
}

OFX_TEST (no_latency)
{
    Rig<Plugin> rig;
    OFX_CHECK (rig.proc.getLatencySamples() == 0);
}

OFX_TEST (fuzz) { ofxtest::checkFuzz<Plugin>(); }
OFX_TEST (state_round_trip) { ofxtest::checkStateRoundTrip<Plugin>(); }
OFX_TEST (mono_switch) { ofxtest::checkMonoSwitch<Plugin>(); }
OFX_TEST (mono_switch_asymmetric_routing)
{
    ofxtest::checkMonoSwitch<Plugin> ("mono", [] (Rig<Plugin>& rig) { setRouting (rig, 100.0f, 0.0f, 30.0f, 70.0f); });
}
OFX_TEST (bypass) { ofxtest::checkBypass<Plugin>(); }
OFX_TEST (latency) { ofxtest::checkLatencyMatchesImpulse<Plugin>(); }
OFX_TEST (translations) { ofxtest::checkTranslations<Plugin>(); }
OFX_TEST (parameter_text) { ofxtest::checkParameterText<Plugin>(); }
OFX_TEST (presets_process) { ofxtest::checkPresetsProcess<Plugin>(); }
OFX_TEST (editor_renders) { ofxtest::checkEditorRenders<Plugin>(); }

// the host resets on transport stop: the next start must not replay audio from before (clicks)
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::stereoRouter::StereoRouterProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::stereoRouter::StereoRouterProcessor>(); }
