// Tests of Officina Sibilance Reducer. Run by CTest at 44.1 and 96 kHz.
#include <ofx/test/ProcessorTests.h>

#include <SibilanceReducerIds.h>
#include <SibilanceReducerProcessor.h>

using namespace ofx::sibilancereducer;
using ofxtest::Rig;
using ofxtest::Signal;

namespace
{
using Plugin = SibilanceReducerProcessor;

/** Magnitude (dB) of the component at `freq` in s[from, from + length) (Goertzel). */
double componentDb (const Signal& s, double freq, double fromSec, double lengthSec)
{
    const double fs = ofxtest::sampleRate();
    const size_t from = (size_t) ofxtest::samples (fromSec), n = (size_t) ofxtest::samples (lengthSec);
    double re = 0.0, im = 0.0;
    for (size_t i = 0; i < n; ++i)
    {
        const double ph = 2.0 * ofxtest::kTestPi * freq * (double) i / fs;
        re += (double) s[from + i] * std::cos (ph);
        im += (double) s[from + i] * std::sin (ph);
    }
    return ofxtest::toDb (2.0 * std::sqrt (re * re + im * im) / (double) n);
}

Signal sum (const Signal& a, const Signal& b)
{
    Signal r (a.size());
    for (size_t i = 0; i < a.size(); ++i)
        r[i] = a[i] + b[i];
    return r;
}

/** 500 Hz tone all the time plus a 7 kHz tone from 0.5 s on. */
Signal voiceAndEss()
{
    const int n = ofxtest::samples (1.0);
    auto ess = ofxtest::sine (n, 7000.0, -10.0);
    std::fill (ess.begin(), ess.begin() + ofxtest::samples (0.5), 0.0f);
    return sum (ofxtest::sine (n, 500.0, -20.0), ess);
}
} // namespace

OFX_TEST (sibilant_tone_is_reduced)
{
    for (int mode : { (int) kSplit, (int) kWide })
    {
        Rig<Plugin> rig;
        rig.set (ids::threshold, -30.0f);
        rig.set (ids::mode, (float) mode);
        const auto in = ofxtest::sine (ofxtest::samples (0.8), 7000.0, -10.0);
        const auto out = rig.run (in);
        OFX_CHECK (ofxtest::peakDbTail (in, 0.2) - ofxtest::peakDbTail (out.l, 0.2) >= 6.0);
    }
}

OFX_TEST (low_tone_is_not_touched_in_split_mode)
{
    Rig<Plugin> rig;
    rig.set (ids::threshold, -30.0f);
    const auto in = ofxtest::sine (ofxtest::samples (0.8), 500.0, -10.0);
    const auto out = rig.run (in);
    OFX_CHECK_NEAR (ofxtest::peakDbTail (out.l, 0.2), ofxtest::peakDbTail (in, 0.2), 0.2);
}

OFX_TEST (split_leaves_the_low_component_alone_and_wide_does_not)
{
    const auto in = voiceAndEss();
    const double reference = componentDb (in, 500.0, 0.75, 0.2);
    {
        Rig<Plugin> rig;
        rig.set (ids::mode, (float) kSplit);
        const auto out = rig.run (in);
        OFX_CHECK_NEAR (componentDb (out.l, 500.0, 0.75, 0.2), reference, 0.2);
        OFX_CHECK (componentDb (in, 7000.0, 0.75, 0.2) - componentDb (out.l, 7000.0, 0.75, 0.2) >= 6.0);
    }
    {
        Rig<Plugin> rig;
        rig.set (ids::mode, (float) kWide);
        const auto out = rig.run (in);
        OFX_CHECK (reference - componentDb (out.l, 500.0, 0.75, 0.2) >= 6.0);
    }
}

OFX_TEST (split_without_reduction_is_a_pure_delay)
{
    const auto in = ofxtest::noise (ofxtest::samples (0.5), 0.1f, 11);
    for (float lookahead : { 0.0f, 2.0f })
    {
        Rig<Plugin> rig;
        rig.set (ids::threshold, 0.0f); // nothing reaches 0 dBFS in the detection band
        rig.set (ids::lookahead, lookahead);
        const int latency = rig.proc.getLatencySamples();
        OFX_CHECK (latency == (int) std::lround (lookahead * 0.001 * ofxtest::sampleRate()));
        const auto out = rig.run (in);
        double maxDiff = 0.0;
        for (size_t i = (size_t) latency; i < in.size(); ++i)
            maxDiff = std::max (maxDiff, (double) std::abs (out.l[i] - in[i - (size_t) latency]));
        OFX_CHECK (maxDiff < 1.0e-6);
    }
}

OFX_TEST (range_limits_the_reduction)
{
    Rig<Plugin> rig;
    rig.set (ids::threshold, -50.0f);
    rig.set (ids::ratio, 20.0f);
    rig.set (ids::range, -6.0f);
    rig.set (ids::mode, (float) kWide);
    const auto in = ofxtest::sine (ofxtest::samples (0.8), 7000.0, -6.0);
    const auto out = rig.run (in);
    OFX_CHECK_NEAR (ofxtest::peakDbTail (in, 0.2) - ofxtest::peakDbTail (out.l, 0.2), 6.0, 0.4);
}

OFX_TEST (auto_threshold_follows_the_broadband_level)
{
    // a lone 7 kHz tone is "all sibilance": reduced at any level
    for (double level : { -45.0, -12.0 })
    {
        Rig<Plugin> rig;
        rig.set (ids::autoThreshold, 1.0f);
        rig.set (ids::threshold, -12.0f); // relative to the broadband level (the band filter costs about 1 dB)
        const auto in = ofxtest::sine (ofxtest::samples (0.8), 7000.0, level);
        const auto out = rig.run (in);
        OFX_CHECK (ofxtest::peakDbTail (in, 0.2) - ofxtest::peakDbTail (out.l, 0.2) >= 6.0);
    }
    // white noise has only a fraction of its energy in the band: below the relative threshold
    Rig<Plugin> rig;
    rig.set (ids::autoThreshold, 1.0f);
    rig.set (ids::threshold, -3.0f);
    const auto in = ofxtest::noise (ofxtest::samples (0.8), 0.2f, 5);
    const auto out = rig.run (in);
    OFX_CHECK_NEAR (ofxtest::rmsDb (out.l, (size_t) ofxtest::samples (0.4)),
                    ofxtest::rmsDb (in, (size_t) ofxtest::samples (0.4)), 0.8);
}

OFX_TEST (listen_modes)
{
    {
        Rig<Plugin> rig;
        rig.set (ids::listen, (float) kListenDetector);
        const auto high = rig.run (ofxtest::sine (ofxtest::samples (0.5), 7000.0, -10.0));
        Rig<Plugin> rig2;
        rig2.set (ids::listen, (float) kListenDetector);
        const auto low = rig2.run (ofxtest::sine (ofxtest::samples (0.5), 500.0, -10.0));
        OFX_CHECK (ofxtest::peakDbTail (high.l, 0.1) > -14.0);
        OFX_CHECK (ofxtest::peakDbTail (low.l, 0.1) < -40.0);
    }
    {
        // processed output + removed signal = (delayed) input
        const auto in = voiceAndEss();
        Rig<Plugin> normal, removed;
        removed.set (ids::listen, (float) kListenRemoved);
        const auto a = normal.run (in);
        const auto b = removed.run (in);
        const int latency = normal.proc.getLatencySamples();
        double maxDiff = 0.0;
        for (size_t i = (size_t) latency; i < in.size(); ++i)
            maxDiff = std::max (maxDiff, (double) std::abs (a.l[i] + b.l[i] - in[i - (size_t) latency]));
        OFX_CHECK (maxDiff < 1.0e-5);
    }
}

OFX_TEST (mix_zero_is_the_delayed_input)
{
    Rig<Plugin> rig;
    rig.set (ids::mix, 0.0f);
    const auto in = voiceAndEss();
    const auto out = rig.run (in);
    const int latency = rig.proc.getLatencySamples();
    double maxDiff = 0.0;
    for (size_t i = (size_t) ofxtest::samples (0.05); i < in.size(); ++i)
        maxDiff = std::max (maxDiff, (double) std::abs (out.l[i] - in[i - (size_t) latency]));
    OFX_CHECK (maxDiff < 1.0e-6);
}

OFX_TEST (latency_matches_impulse)
{
    ofxtest::checkLatencyMatchesImpulse<Plugin> (
        [] (Rig<Plugin>& r)
        {
            r.set (ids::threshold, 0.0f);
            r.set (ids::lookahead, 3.0f);
        });
}

OFX_TEST (bypass_with_lookahead)
{
    ofxtest::checkBypass<Plugin> ([] (Rig<Plugin>& r) { r.set (ids::lookahead, 3.0f); });
}

OFX_TEST (fuzz) { ofxtest::checkFuzz<Plugin>(); }
OFX_TEST (state_round_trip) { ofxtest::checkStateRoundTrip<Plugin>(); }
OFX_TEST (mono_switch) { ofxtest::checkMonoSwitch<Plugin>(); }
OFX_TEST (translations) { ofxtest::checkTranslations<Plugin>(); }
OFX_TEST (parameter_text) { ofxtest::checkParameterText<Plugin>(); }
OFX_TEST (presets_process) { ofxtest::checkPresetsProcess<Plugin>(); }
OFX_TEST (editor_renders) { ofxtest::checkEditorRenders<Plugin>(); }

// the host resets on transport stop: the next start must not replay audio from before (clicks)
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::sibilancereducer::SibilanceReducerProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::sibilancereducer::SibilanceReducerProcessor>(); }
