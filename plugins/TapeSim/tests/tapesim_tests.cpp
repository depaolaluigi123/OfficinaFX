// Tests of Officina Tape Sim (see plugins/TapeSim/SPEC.md). Run by CTest at 44.1 and 96 kHz.
#include <ofx/test/ProcessorTests.h>

#include <functional>

#include <TapeSimIds.h>
#include <TapeSimProcessor.h>

using namespace ofx::tapesim;
using ofxtest::Rig;
using ofxtest::Signal;

namespace
{
using Plugin = TapeSimProcessor;

/** Every colour amount at zero, "High output" (clean) tape, 15 ips. */
void cleanSetup (Rig<Plugin>& rig)
{
    rig.set (ids::tapeType, (float) kHighOutput);
    rig.set (ids::speed, (float) kIps15);
    rig.set (ids::saturation, 0.0f);
    rig.set (ids::headBump, 0.0f);
    rig.set (ids::bias, 0.0f);
    rig.set (ids::hiss, 0.0f);
    rig.set (ids::asperity, 0.0f);
    rig.set (ids::crosstalk, 0.0f);
    rig.set (ids::wowDepth, 0.0f);
    rig.set (ids::flutterDepth, 0.0f);
    rig.set (ids::delayWet, 0.0f);
}

double tailRmsDb (const Signal& s, double seconds)
{
    const size_t len = std::min (s.size(), (size_t) (seconds * ofxtest::sampleRate()));
    return ofxtest::rmsDb (s, s.size() - len, s.size());
}

/** Gain (dB) of a sine through the rig; the analysis window holds whole cycles (0.2 s). */
double gainAt (Rig<Plugin>& rig, double hz, double levelDb = -20.0)
{
    const double seconds = hz < 60.0 ? 2.5 : 1.0;
    const auto in = ofxtest::sine (ofxtest::samples (seconds), hz, levelDb);
    const auto out = rig.run (in);
    return tailRmsDb (out.l, 0.2) - tailRmsDb (in, 0.2);
}

double harmonicAmp (const Signal& s, double f0, int k, int cycles)
{
    const double fs = ofxtest::sampleRate();
    const size_t len = (size_t) std::llround (cycles * fs / f0);
    const size_t start = s.size() - len;
    double re = 0.0, im = 0.0;
    for (size_t i = 0; i < len; ++i)
    {
        const double ph = 2.0 * ofxtest::kTestPi * f0 * k * (double) i / fs;
        re += s[start + i] * std::cos (ph);
        im += s[start + i] * std::sin (ph);
    }
    return 2.0 * std::sqrt (re * re + im * im) / (double) len;
}

/** Total harmonic distortion (%) of a 1 kHz sine of the given level, after the settings of `setup`. */
double thdPercent (double levelDb, const std::function<void (Rig<Plugin>&)>& setup)
{
    Rig<Plugin> rig;
    setup (rig);
    const auto out = rig.run (ofxtest::sine (ofxtest::samples (1.5), 1000.0, levelDb));
    const double a1 = harmonicAmp (out.l, 1000.0, 1, 400);
    double rest = 0.0;
    for (int k = 2; k <= 9; ++k)
        rest += std::pow (harmonicAmp (out.l, 1000.0, k, 400), 2.0);
    return 100.0 * std::sqrt (rest) / a1;
}

/** Position of the largest |sample| in [from, to). */
size_t peakIn (const Signal& s, size_t from, size_t to)
{
    size_t best = from;
    for (size_t i = from; i < std::min (to, s.size()); ++i)
        if (std::abs (s[i]) > std::abs (s[best]))
            best = i;
    return best;
}
} // namespace

OFX_TEST (clean_setting_is_transparent)
{
    Rig<Plugin> rig;
    cleanSetup (rig);
    for (double hz : { 30.0, 50.0, 100.0, 300.0, 1000.0, 3000.0, 6000.0, 10000.0, 14000.0, 16000.0 })
    {
        const double g = gainAt (rig, hz);
        OFX_CHECK_NEAR (g, 0.0, 0.5);
        if (std::abs (g) > 0.5)
            std::printf ("    %.0f Hz: %.2f dB\n", hz, g);
    }
}

OFX_TEST (thd_rises_with_level)
{
    auto setup = [] (Rig<Plugin>& rig) { rig.set (ids::saturation, 60.0f); };
    const double low = thdPercent (-30.0, setup), mid = thdPercent (-18.0, setup), high = thdPercent (-6.0, setup);
    std::printf ("    THD %.4f %% @-30, %.4f %% @-18, %.3f %% @-6 dBFS\n", low, mid, high);
    OFX_CHECK (low < mid && mid < high);
    OFX_CHECK (high > 0.5);
}

OFX_TEST (thd_rises_with_negative_bias)
{
    auto make = [] (float bias) { return [bias] (Rig<Plugin>& rig) { rig.set (ids::saturation, 55.0f); rig.set (ids::bias, bias); }; };
    const double under = thdPercent (-12.0, make (-40.0f)), normal = thdPercent (-12.0, make (0.0f)), over = thdPercent (-12.0, make (40.0f));
    std::printf ("    THD under-bias %.3f %%, nominal %.3f %%, over-bias %.3f %%\n", under, normal, over);
    OFX_CHECK (under > normal && normal > over);
}

OFX_TEST (saturation_zero_is_linear_and_amount_adds_distortion)
{
    auto none = [] (Rig<Plugin>& rig) { rig.set (ids::saturation, 0.0f); };
    auto some = [] (Rig<Plugin>& rig) { rig.set (ids::saturation, 80.0f); };
    OFX_CHECK (thdPercent (-6.0, none) < 0.02);
    OFX_CHECK (thdPercent (-6.0, some) > 10.0 * thdPercent (-6.0, none));
}

OFX_TEST (head_bump_boosts_low_frequencies_at_15_ips)
{
    Rig<Plugin> flat, bumped;
    cleanSetup (flat);
    cleanSetup (bumped);
    bumped.set (ids::headBump, 100.0f);
    const double ref = gainAt (bumped, 1000.0);
    double best = -100.0;
    for (double hz : { 40.0, 62.0, 100.0 })
        best = std::max (best, gainAt (bumped, hz) - ref);
    std::printf ("    head bump at 15 ips: %.2f dB (max of 40/62/100 Hz)\n", best);
    OFX_CHECK (best > 2.5);
    OFX_CHECK_NEAR (gainAt (bumped, 6000.0) - ref, 0.0, 0.5);
    OFX_CHECK_NEAR (gainAt (flat, 62.0) - gainAt (flat, 1000.0), 0.0, 0.3);
    // the bump moves with the speed
    Rig<Plugin> slow;
    cleanSetup (slow);
    slow.set (ids::speed, (float) kIps7_5);
    slow.set (ids::headBump, 100.0f);
    const double slowRef = gainAt (slow, 1000.0);
    OFX_CHECK (gainAt (slow, 38.0) - slowRef > gainAt (slow, 100.0) - slowRef);
}

OFX_TEST (bias_tilts_high_frequencies)
{
    Rig<Plugin> under, over, nominal;
    for (auto* r : { &under, &over, &nominal })
        cleanSetup (*r);
    under.set (ids::bias, -50.0f);
    over.set (ids::bias, 50.0f);
    const double u = gainAt (under, 14000.0) - gainAt (under, 1000.0);
    const double o = gainAt (over, 14000.0) - gainAt (over, 1000.0);
    const double n = gainAt (nominal, 14000.0) - gainAt (nominal, 1000.0);
    std::printf ("    14 kHz vs 1 kHz: under %.2f dB, nominal %.2f dB, over %.2f dB\n", u, n, o);
    OFX_CHECK (u > n + 2.0);
    OFX_CHECK (o < n - 2.0);
}

OFX_TEST (cassette_is_duller_than_reel)
{
    Rig<Plugin> reel, cassette;
    cleanSetup (reel);
    cleanSetup (cassette);
    reel.set (ids::tapeType, (float) kStandard);
    cassette.set (ids::tapeType, (float) kStandard);
    cassette.set (ids::machine, (float) kCassette);
    const double r = gainAt (reel, 12000.0), c = gainAt (cassette, 12000.0);
    std::printf ("    12 kHz: reel %.2f dB, cassette %.2f dB\n", r, c);
    OFX_CHECK (c < r - 4.0);
}

OFX_TEST (quality_controls_degrade)
{
    Rig<Plugin> good, bad;
    cleanSetup (good);
    cleanSetup (bad);
    bad.set (ids::headQuality, 0.0f);
    bad.set (ids::tapeQuality, 0.0f);
    OFX_CHECK (gainAt (bad, 14000.0) < gainAt (good, 14000.0) - 5.0);
}

OFX_TEST (wow_and_flutter_modulate_pitch)
{
    Rig<Plugin> steady, moving;
    cleanSetup (steady);
    cleanSetup (moving);
    moving.set (ids::wowDepth, 100.0f);
    moving.set (ids::flutterDepth, 100.0f);
    const auto in = ofxtest::sine (ofxtest::samples (3.0), 1000.0, -12.0);
    const auto a = steady.run (in), b = moving.run (in);
    // the steady output is a clean sine; the modulated one has energy outside the 1 kHz line
    auto lineFraction = [&] (const Signal& s)
    {
        const double total = ofxtest::rmsLinear (s, s.size() / 2);
        const double line = harmonicAmp (s, 1000.0, 1, 1000) / std::sqrt (2.0);
        return line / total;
    };
    OFX_CHECK (lineFraction (a.l) > 0.99);
    OFX_CHECK (lineFraction (b.l) < 0.97);
    OFX_CHECK (ofxtest::isBounded (b.l, 2.0f));
}

OFX_TEST (noise_sources_are_silent_by_default)
{
    Rig<Plugin> rig;
    const auto out = rig.run (ofxtest::silence (ofxtest::samples (0.5)));
    OFX_CHECK (ofxtest::peakDb (out.l) < -140.0 && ofxtest::peakDb (out.r) < -140.0);

    Rig<Plugin> hissy;
    hissy.set (ids::hiss, 100.0f);
    const auto h = hissy.run (ofxtest::silence (ofxtest::samples (1.0)));
    const double level = tailRmsDb (h.l, 0.5);
    std::printf ("    hiss 100: %.1f dBFS RMS\n", level);
    OFX_CHECK (level > -70.0 && level < -35.0);
    OFX_CHECK (ofxtest::nullDb (h.l, h.r) > -3.0); // the two channels carry independent noise
}

OFX_TEST (link_io_compensates_input_gain)
{
    Rig<Plugin> rig;
    cleanSetup (rig);
    rig.set (ids::inputLevel, 9.0f);
    rig.set (ids::linkIO, 1.0f);
    OFX_CHECK_NEAR (gainAt (rig, 1000.0), 0.0, 0.2);
}

OFX_TEST (output_clip_limits_peaks)
{
    Rig<Plugin> rig;
    cleanSetup (rig);
    rig.set (ids::outputLevel, 12.0f);
    rig.set (ids::outClip, 1.0f);
    const auto out = rig.run (ofxtest::sine (ofxtest::samples (0.5), 1000.0, -2.0));
    OFX_CHECK (ofxtest::peakLinear (out.l) <= 1.0001);
    OFX_CHECK (ofxtest::peakLinear (out.l) > 0.9);
}

OFX_TEST (crosstalk_bleeds_between_channels)
{
    Rig<Plugin> rig;
    cleanSetup (rig);
    rig.set (ids::crosstalk, 100.0f);
    const auto tone = ofxtest::sine (ofxtest::samples (0.6), 500.0, -10.0);
    const auto out = rig.run (tone, ofxtest::silence ((int) tone.size()), nullptr, nullptr, 480);
    const double bleed = ofxtest::peakDbTail (out.r, 0.2) - ofxtest::peakDbTail (out.l, 0.2);
    std::printf ("    crosstalk 100%%: %.1f dB\n", bleed);
    OFX_CHECK (bleed > -30.0 && bleed < -18.0);
}

namespace
{
/** Echo test rig: an impulse recorded by the tape, repeats read back through the filters set wide open. */
Signal echoes (Rig<Plugin>& rig, double seconds)
{
    rig.set (ids::delayWet, 100.0f);
    rig.set (ids::delayLP, 20000.0f);
    rig.set (ids::delayHP, 20.0f);
    return rig.run (ofxtest::impulse (ofxtest::samples (seconds), 500, 0.5f), 4096).l;
}
} // namespace

OFX_TEST (slap_delay_repeats_once_at_the_set_time)
{
    Rig<Plugin> rig;
    cleanSetup (rig);
    rig.set (ids::delayMode, (float) kSlap);
    rig.set (ids::delayTimeL, 100.0f);
    rig.set (ids::delayTimeR, 100.0f);
    const auto out = echoes (rig, 1.2);
    const size_t main = peakIn (out, 0, (size_t) ofxtest::samples (0.04));
    const size_t echo = peakIn (out, main + (size_t) ofxtest::samples (0.05), (size_t) ofxtest::samples (0.6));
    const double ms = 1000.0 * (double) (echo - main) / ofxtest::sampleRate();
    OFX_CHECK_NEAR (ms, 100.0, 1.0);
    // slap does not feed back: nothing at 200 ms
    const size_t second = peakIn (out, main + (size_t) ofxtest::samples (0.19), main + (size_t) ofxtest::samples (0.21));
    OFX_CHECK (std::abs (out[second]) < 0.1 * std::abs (out[echo]));
}

OFX_TEST (feedback_delay_produces_decaying_repeats)
{
    Rig<Plugin> rig;
    cleanSetup (rig);
    rig.set (ids::delayMode, (float) kFeedback);
    rig.set (ids::delayTimeL, 80.0f);
    rig.set (ids::delayTimeR, 80.0f);
    rig.set (ids::delayFeedback, 50.0f);
    const auto out = echoes (rig, 1.2);
    const size_t main = peakIn (out, 0, (size_t) ofxtest::samples (0.04));
    const size_t e1 = peakIn (out, main + (size_t) ofxtest::samples (0.07), main + (size_t) ofxtest::samples (0.09));
    const size_t e2 = peakIn (out, main + (size_t) ofxtest::samples (0.15), main + (size_t) ofxtest::samples (0.17));
    const size_t e3 = peakIn (out, main + (size_t) ofxtest::samples (0.23), main + (size_t) ofxtest::samples (0.25));
    OFX_CHECK (std::abs (out[e1]) > 0.05);
    OFX_CHECK (std::abs (out[e2]) < std::abs (out[e1]) && std::abs (out[e2]) > 0.2 * std::abs (out[e1]));
    OFX_CHECK (std::abs (out[e3]) < std::abs (out[e2]));
}

OFX_TEST (multi_head_taps_follow_the_head_distances)
{
    Rig<Plugin> rig;
    cleanSetup (rig);
    rig.set (ids::delayMode, (float) kMultiHead);
    rig.set (ids::delayTimeL, 50.0f);
    rig.set (ids::delayTimeR, 50.0f);
    rig.set (ids::delayFeedback, 0.0f);
    for (int k = 1; k <= kNumHeads; ++k)
    {
        rig.set (ids::headLevel (k).c_str(), 0.0f);
        rig.set (ids::headPan (k).c_str(), 0.0f);
    }
    rig.set (ids::headDistance (1).c_str(), 1.0f);
    rig.set (ids::headDistance (2).c_str(), 2.0f);
    rig.set (ids::headDistance (3).c_str(), 3.0f);
    rig.set (ids::headDistance (4).c_str(), 4.0f);
    const auto out = echoes (rig, 1.0);
    const size_t main = peakIn (out, 0, (size_t) ofxtest::samples (0.04));
    for (int k = 1; k <= kNumHeads; ++k)
    {
        const size_t centre = main + (size_t) ofxtest::samples (0.05 * k);
        const size_t e = peakIn (out, centre - (size_t) ofxtest::samples (0.004), centre + (size_t) ofxtest::samples (0.004));
        OFX_CHECK_NEAR (1000.0 * (double) (e - main) / ofxtest::sampleRate(), 50.0 * k, 1.0);
        OFX_CHECK (std::abs (out[e]) > 0.1);
    }
}

OFX_TEST (delay_sync_uses_the_host_tempo_fallback)
{
    // no playhead in the test rig: 120 bpm, so a quarter note is 500 ms
    Rig<Plugin> rig;
    cleanSetup (rig);
    rig.set (ids::delayMode, (float) kSlap);
    rig.set (ids::delaySync, 5.0f); // 1/4
    const auto out = echoes (rig, 1.5);
    const size_t main = peakIn (out, 0, (size_t) ofxtest::samples (0.04));
    const size_t echo = peakIn (out, main + (size_t) ofxtest::samples (0.2), (size_t) ofxtest::samples (0.9));
    OFX_CHECK_NEAR (1000.0 * (double) (echo - main) / ofxtest::sampleRate(), 500.0, 1.5);
}

OFX_TEST (delay_off_adds_nothing)
{
    Rig<Plugin> a, b;
    cleanSetup (a);
    cleanSetup (b);
    b.set (ids::delayWet, 100.0f); // mode is Off: no effect
    const auto in = ofxtest::noise (ofxtest::samples (0.4), 0.3f, 9);
    OFX_CHECK (ofxtest::nullDb (a.run (in).l, b.run (in).l) < -100.0);
}

OFX_TEST (pan_double_click_is_the_centre)
{
    // The pans are the only -100..100 sliders of this editor: double click = centre.
    Rig<Plugin> rig;
    std::unique_ptr<juce::AudioProcessorEditor> editor (rig.proc.createEditor());
    OFX_CHECK (editor != nullptr);
    if (editor == nullptr)
        return;
    int pans = 0, found = 0;
    for (auto* p : rig.proc.getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (p))
            pans += r->getParameterID().containsIgnoreCase ("pan") ? 1 : 0;
    std::function<void (juce::Component&)> walk = [&] (juce::Component& c)
    {
        if (auto* s = dynamic_cast<juce::Slider*> (&c))
            if (s->getMinimum() == -100.0 && s->getMaximum() == 100.0)
            {
                ++found;
                OFX_CHECK (s->getDoubleClickReturnValue() == 0.0);
            }
        for (auto* child : c.getChildren())
            walk (*child);
    };
    walk (*editor);
    OFX_CHECK (pans > 0 && found == pans);
}

OFX_TEST (fuzz) { ofxtest::checkFuzz<Plugin>(); }
OFX_TEST (state_round_trip) { ofxtest::checkStateRoundTrip<Plugin>(); }
OFX_TEST (mono_switch) { ofxtest::checkMonoSwitch<Plugin>(); }
OFX_TEST (mono_switch_with_noise_and_delay)
{
    ofxtest::checkMonoSwitch<Plugin> ("mono", [] (Rig<Plugin>& rig)
    {
        rig.set (ids::hiss, 80.0f);
        rig.set (ids::asperity, 80.0f);
        rig.set (ids::tapeQuality, 20.0f);
        rig.set (ids::delayMode, (float) kMultiHead);
        rig.set (ids::delayWet, 60.0f);
    });
}
OFX_TEST (bypass) { ofxtest::checkBypass<Plugin>(); }
OFX_TEST (latency) { ofxtest::checkLatencyMatchesImpulse<Plugin> (cleanSetup); }
OFX_TEST (translations) { ofxtest::checkTranslations<Plugin>(); }
OFX_TEST (parameter_text) { ofxtest::checkParameterText<Plugin>(); }
OFX_TEST (presets_process) { ofxtest::checkPresetsProcess<Plugin>(); }
OFX_TEST (editor_renders) { ofxtest::checkEditorRenders<Plugin>(); }

// the host resets on transport stop: the next start must not replay audio from before (clicks)
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::tapesim::TapeSimProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::tapesim::TapeSimProcessor>(); }
