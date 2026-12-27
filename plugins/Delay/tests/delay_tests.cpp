// Tests of Officina Delay (see plugins/Delay/SPEC.md); run at 44.1 and 96 kHz by CTest.
#include <ofx/test/ProcessorTests.h>

#include <functional>

#include <DelayEditor.h>
#include <DelayIds.h>
#include <DelayProcessor.h>

#include <cmath>

using namespace ofx::delay;
using ofxtest::Signal;
using ofxtest::samples;
using ofxtest::sampleRate;

namespace
{
using Rig = ofxtest::Rig<DelayProcessor>;

struct MockPlayHead : juce::AudioPlayHead
{
    double bpm = 120.0, ppq = 0.0;
    bool playing = true;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo info;
        info.setBpm (bpm);
        info.setPpqPosition (ppq);
        info.setIsPlaying (playing);
        info.setTimeSignature (TimeSignature { 4, 4 });
        return info;
    }
};

void set (Rig& rig, const std::string& id, float v) { rig.set (id.c_str(), v); }

/** Mix 100 %, no feedback: the output is the wet signal alone. */
void wetOnly (Rig& rig, int engine = kSingle)
{
    rig.set (ids::engine, (float) engine);
    rig.set (ids::mix, 100.0f);
    rig.set (ids::feedback, 0.0f);
}

int samplesFor (double ms) { return (int) std::lround (ms * 0.001 * sampleRate()); }

// Log-scaled parameters are stored as floats, so a "100 ms" setting reads back as 100.0001 ms: amplitudes
// at the nominal tap positions are accurate to about 1e-3 (positions themselves are exact to the sample).
constexpr double kTol = 5.0e-3;
} // namespace

OFX_TEST (t01_first_repeat_unsynced)
{
    for (double ms : { 250.0, 100.3, 1.0, 1000.0 })
    {
        Rig rig;
        wetOnly (rig);
        rig.set (ids::time, (float) ms);
        const int pos = 100;
        const auto out = rig.run (ofxtest::impulse (samples (1.2), pos, 1.0f), 333);
        const int expected = pos + samplesFor (ms);
        OFX_CHECK (std::abs ((int) ofxtest::peakPosition (out.l) - expected) <= 1);
        OFX_CHECK (std::abs ((int) ofxtest::peakPosition (out.r) - expected) <= 1);
        OFX_CHECK (ofxtest::peakLinear (out.l, 0, (size_t) expected - 3) < 1.0e-6);
    }
}

OFX_TEST (t02_first_repeat_synced_mock_playhead)
{
    struct Case
    {
        int sync;
        double bpm, beats;
    };
    // 1/8 = index 10, dotted 1/4 = index 14, 1/4 triplet = index 15
    for (const auto& c : { Case { 10, 90.0, 0.5 }, Case { 14, 140.0, 1.5 }, Case { 15, 100.0, 2.0 / 3.0 } })
    {
        MockPlayHead head;
        head.bpm = c.bpm;
        Rig rig;
        rig.proc.setPlayHead (&head);
        wetOnly (rig);
        rig.set (ids::sync, (float) c.sync);
        rig.set (ids::time, 777.0f); // ignored while synced
        const int pos = 50;
        const auto out = rig.run (ofxtest::impulse (samples (1.5), pos, 1.0f), 480);
        const double expected = pos + c.beats * 60.0 / c.bpm * sampleRate();
        OFX_CHECK (std::abs ((double) ofxtest::peakPosition (out.l) - expected) <= 1.0);
        rig.proc.setPlayHead (nullptr);
    }

    // no playhead: falls back to 120 BPM (1/4 = 500 ms)
    Rig rig;
    wetOnly (rig);
    rig.set (ids::sync, 13.0f);
    const auto out = rig.run (ofxtest::impulse (samples (1.0), 0, 1.0f));
    OFX_CHECK (std::abs ((int) ofxtest::peakPosition (out.l) - samplesFor (500.0)) <= 1);
}

OFX_TEST (t03_feedback_stays_bounded)
{
    for (float fb : { 100.0f, 110.0f })
        for (int engine : { (int) kSingle, (int) kPingPong, (int) kMultiTap, (int) kMultiband })
        {
            Rig rig;
            rig.set (ids::engine, (float) engine);
            rig.set (ids::feedback, fb);
            rig.set (ids::mix, 50.0f);
            rig.set (ids::time, 60.0f);
            for (int k = 1; k <= kNumBands; ++k)
                set (rig, ids::bandFeedback (k), fb);
            rig.set (ids::fbTapTime, 70.0f);
            rig.set (ids::fbTapGain, -6.0f);
            const int seconds = engine == kSingle ? 60 : 12; // the full minute for the main engine
            const auto in = ofxtest::noise (samples (seconds), 0.5f, 3);
            const auto out = rig.run (in, 480);
            OFX_CHECK (ofxtest::isBounded (out.l, 20.0f) && ofxtest::isBounded (out.r, 20.0f));
        }
}

OFX_TEST (t04_multitap_positions)
{
    Rig rig;
    wetOnly (rig, kMultiTap);
    const double times[] = { 100.0, 200.0, 350.0 };
    for (int k = 1; k <= kNumTaps; ++k)
    {
        set (rig, ids::tapOn (k), k <= 3 ? 1.0f : 0.0f);
        set (rig, ids::tapTime (k), k <= 3 ? (float) times[k - 1] : 500.0f);
        set (rig, ids::tapGain (k), 0.0f);
        set (rig, ids::tapPan (k), 0.0f);
    }
    const int pos = 40;
    const auto out = rig.run (ofxtest::impulse (samples (1.0), pos, 1.0f), 211);
    int peaks = 0;
    for (size_t i = 0; i < out.l.size(); ++i)
        if (std::abs (out.l[i]) > 0.1f)
            ++peaks;
    OFX_CHECK (peaks == 3);
    for (double t : times)
    {
        const size_t at = (size_t) (pos + samplesFor (t));
        OFX_CHECK_NEAR (out.l[at], 1.0, kTol);
        OFX_CHECK_NEAR (out.r[at], 1.0, kTol);
    }

    // per-tap gain and pan
    set (rig, ids::tapGain (2), -6.0206f);
    set (rig, ids::tapPan (3), 100.0f);
    const auto out2 = rig.run (ofxtest::impulse (samples (1.0), pos, 1.0f), 211);
    OFX_CHECK_NEAR (out2.l[(size_t) (pos + samplesFor (200.0))], 0.5, kTol);
    OFX_CHECK_NEAR (out2.l[(size_t) (pos + samplesFor (350.0))], 0.0, kTol);
    OFX_CHECK_NEAR (out2.r[(size_t) (pos + samplesFor (350.0))], std::sqrt (2.0), kTol);
}

OFX_TEST (t05_multitap_snap_and_feedback_tap)
{
    MockPlayHead head;
    head.bpm = 120.0; // 1/16 note = 125 ms
    Rig rig;
    rig.proc.setPlayHead (&head);
    wetOnly (rig, kMultiTap);
    for (int k = 1; k <= kNumTaps; ++k)
        set (rig, ids::tapOn (k), 0.0f);
    set (rig, ids::tapOn (1), 1.0f);
    set (rig, ids::tapTime (1), 131.0f);
    set (rig, ids::tapGain (1), 0.0f);
    set (rig, ids::tapPan (1), 0.0f);
    rig.set (ids::snap, 1.0f);
    const auto out = rig.run (ofxtest::impulse (samples (0.6), 0, 1.0f));
    OFX_CHECK (std::abs ((int) ofxtest::peakPosition (out.l) - samplesFor (125.0)) <= 1);
    rig.proc.setPlayHead (nullptr);

    // feedback tap: tap 1 fed back through the loop gives repeats at multiples of tap 1's time
    Rig fb;
    wetOnly (fb, kMultiTap);
    for (int k = 1; k <= kNumTaps; ++k)
        set (fb, ids::tapOn (k), 0.0f);
    set (fb, ids::tapOn (1), 1.0f);
    set (fb, ids::tapTime (1), 100.0f);
    set (fb, ids::tapGain (1), 0.0f);
    set (fb, ids::tapPan (1), 0.0f);
    fb.set (ids::fbSource, 0.0f);
    fb.set (ids::feedback, 50.0f);
    const auto o2 = fb.run (ofxtest::impulse (samples (0.6), 0, 1.0f));
    OFX_CHECK_NEAR (o2.l[(size_t) samplesFor (100.0)], 1.0, kTol);
    OFX_CHECK_NEAR (o2.l[(size_t) samplesFor (200.0)], 0.5, kTol);
    OFX_CHECK_NEAR (o2.l[(size_t) samplesFor (300.0)], 0.25, kTol);
}

OFX_TEST (t06_mix_zero_is_null_without_latency)
{
    for (int engine = 0; engine < 4; ++engine)
    {
        Rig rig;
        rig.set (ids::engine, (float) engine);
        rig.set (ids::mix, 0.0f);
        rig.set (ids::feedback, 90.0f);
        OFX_CHECK (rig.proc.getLatencySamples() == 0);
        const auto in = ofxtest::noise (samples (0.5), 0.5f, 11);
        const auto in2 = ofxtest::sine (samples (0.5), 330.0, -6.0);
        const auto out = rig.run (in, in2, nullptr, nullptr, 257);
        double maxDiff = 0.0;
        for (size_t i = 0; i < in.size(); ++i)
            maxDiff = std::max ({ maxDiff, (double) std::abs (out.l[i] - in[i]), (double) std::abs (out.r[i] - in2[i]) });
        OFX_CHECK (maxDiff <= ofxtest::kSampleTolerance);
    }
}

OFX_TEST (t07_ping_pong_alternates)
{
    Rig rig;
    wetOnly (rig, kPingPong);
    rig.set (ids::time, 100.0f);
    rig.set (ids::feedback, 80.0f);
    const auto in = ofxtest::impulse (samples (1.0), 0, 1.0f);
    const auto out = rig.run (in, in, nullptr, nullptr, 480);
    const size_t t = (size_t) samplesFor (100.0);
    OFX_CHECK_NEAR (out.l[t], 1.0, kTol);
    OFX_CHECK_NEAR (out.r[t], 0.0, kTol);
    OFX_CHECK_NEAR (out.r[2 * t], 0.8, kTol);
    OFX_CHECK_NEAR (out.l[2 * t], 0.0, kTol);
    OFX_CHECK_NEAR (out.l[3 * t], 0.64, kTol);

    // R/L time ratio
    Rig r2;
    wetOnly (r2, kPingPong);
    r2.set (ids::time, 100.0f);
    r2.set (ids::offset, 2.0f);
    r2.set (ids::feedback, 50.0f);
    const auto o2 = r2.run (in, in, nullptr, nullptr, 480);
    OFX_CHECK_NEAR (o2.l[t], 1.0, kTol);
    OFX_CHECK_NEAR (o2.r[t + 2 * t], 0.5, kTol);
}

OFX_TEST (t08_freeze_holds_the_loop)
{
    Rig rig;
    rig.set (ids::mix, 100.0f);
    rig.set (ids::time, 100.0f);
    rig.set (ids::feedback, 30.0f);
    const auto burst = ofxtest::noise (samples (1.0), 0.3f, 5);
    rig.run (burst, 480);
    rig.set (ids::freeze, 1.0f);
    const auto silent = ofxtest::silence (samples (3.0));
    const auto out = rig.run (silent, 480);
    const double early = ofxtest::rmsDb (out.l, (size_t) samples (0.2), (size_t) samples (0.4));
    const double late = ofxtest::rmsDb (out.l, (size_t) samples (2.6), (size_t) samples (2.8));
    OFX_CHECK (early > -30.0);
    OFX_CHECK_NEAR (late, early, 1.0);
}

OFX_TEST (t09_ducking_lowers_the_wet)
{
    auto wetRms = [] (float duck)
    {
        Rig rig;
        wetOnly (rig);
        rig.set (ids::time, 100.0f);
        rig.set (ids::duck, duck);
        const auto out = rig.run (ofxtest::noise (samples (1.0), 0.5f, 8), 480);
        return ofxtest::rmsLinear (out.l, (size_t) samples (0.3), out.l.size());
    };
    OFX_CHECK (wetRms (100.0f) < 0.25 * wetRms (0.0f));
}

OFX_TEST (t10_multiband_bands_are_independent)
{
    auto run = [] (bool muteMiddle)
    {
        Rig rig;
        rig.set (ids::engine, (float) kMultiband);
        rig.set (ids::mix, 100.0f);
        const double times[] = { 100.0, 200.0, 300.0 };
        for (int k = 1; k <= kNumBands; ++k)
        {
            set (rig, ids::bandTime (k), (float) times[k - 1]);
            set (rig, ids::bandFeedback (k), 0.0f);
        }
        set (rig, ids::bandMute (2), muteMiddle ? 1.0f : 0.0f);
        return rig.run (ofxtest::impulse (samples (0.6), 0, 1.0f), 480);
    };
    auto energy = [] (const Signal& s, double centreMs)
    {
        const size_t c = (size_t) samplesFor (centreMs), w = (size_t) samplesFor (12.0);
        double e = 0.0;
        for (size_t i = c - w; i < c + w; ++i)
            e += (double) s[i] * s[i];
        return e;
    };
    const auto a = run (false);
    const double e1 = energy (a.l, 100.0), e2 = energy (a.l, 200.0), e3 = energy (a.l, 300.0), none = energy (a.l, 150.0);
    OFX_CHECK (e1 > 1.0e-3 && e2 > 1.0e-3 && e3 > 1.0e-3);
    OFX_CHECK (none < 1.0e-3 * std::min ({ e1, e2, e3 }));
    const auto b = run (true);
    OFX_CHECK (energy (b.l, 200.0) < 1.0e-6 * e2);
    OFX_CHECK_NEAR (energy (b.l, 100.0), e1, 1.0e-9);
}

OFX_TEST (t11_characters_and_filters_behave)
{
    // characters change the repeats but never the first-stage timing; filters darken the repeats
    auto rmsOf = [] (int character, float lo)
    {
        Rig rig;
        wetOnly (rig);
        rig.set (ids::time, 50.0f);
        rig.set (ids::feedback, 60.0f);
        rig.set (ids::character, (float) character);
        rig.set (ids::loPass, lo);
        const auto out = rig.run (ofxtest::sine (samples (1.0), 6000.0, -6.0), 480);
        return ofxtest::rmsLinear (out.l, (size_t) samples (0.5), out.l.size());
    };
    OFX_CHECK (rmsOf (kAnalog, 20000.0f) < rmsOf (kDigital, 20000.0f)); // darkening per repeat
    OFX_CHECK (rmsOf (kDigital, 1000.0f) < 0.6 * rmsOf (kDigital, 20000.0f));
    for (int c = 0; c < 4; ++c)
        OFX_CHECK (rmsOf (c, 20000.0f) > 0.0);
}

OFX_TEST (t12_modulation_changes_the_signal)
{
    Rig rig;
    wetOnly (rig);
    rig.set (ids::time, 20.0f);
    rig.set (ids::modDepth, 4.0f);
    rig.set (ids::modRate, 2.0f);
    const auto in = ofxtest::sine (samples (1.0), 1000.0, -6.0);
    const auto out = rig.run (in, 480);
    Rig fixed;
    wetOnly (fixed);
    fixed.set (ids::time, 20.0f);
    const auto ref = fixed.run (in, 480);
    OFX_CHECK (ofxtest::nullDb (out.l, ref.l) > -20.0);
    OFX_CHECK (ofxtest::isBounded (out.l, 2.0f));
}

OFX_TEST (t13_parameter_ids_from_the_spec)
{
    Rig rig;
    const char* names[] = { "engine", "time", "sync", "feedback", "mix", "outGain", "hiPass", "loPass", "character",
                            "modRate", "modDepth", "width", "phaseL", "phaseR", "freeze", "duck", "duckRelease",
                            "offset", "snap", "fbSource", "split1", "split2", "mono", "bypass" };
    for (auto* n : names)
        OFX_CHECK (rig.proc.getState().getParameter (n) != nullptr);
    for (int k = 1; k <= kNumTaps; ++k)
        for (auto id : { ids::tapOn (k), ids::tapTime (k), ids::tapGain (k), ids::tapPan (k), ids::tapFilter (k) })
            OFX_CHECK (rig.proc.getState().getParameter (id.c_str()) != nullptr);
    for (int k = 1; k <= kNumBands; ++k)
        for (auto id : { ids::bandMute (k), ids::bandTime (k), ids::bandFeedback (k), ids::bandGain (k),
                         ids::bandCross (k), ids::bandModRate (k), ids::bandModDepth (k) })
            OFX_CHECK (rig.proc.getState().getParameter (id.c_str()) != nullptr);
}

OFX_TEST (t14_tap_tempo)
{
    std::vector<double> history;
    OFX_CHECK (DelayEditor::registerTap (history, 1000.0) < 0.0);
    OFX_CHECK_NEAR (DelayEditor::registerTap (history, 1500.0), 500.0, 1.0e-9);
    OFX_CHECK_NEAR (DelayEditor::registerTap (history, 2010.0), 505.0, 1.0e-9);
    OFX_CHECK (DelayEditor::registerTap (history, 9000.0) < 0.0); // long pause restarts
}

OFX_TEST (t15_factory_presets)
{
    Rig rig;
    OFX_CHECK (rig.proc.getPresets().getNumFactory() >= 4 && rig.proc.getPresets().getNumFactory() <= 8);
    OFX_CHECK (rig.proc.getPresets().getAllNames()[0] == "Default");
    ofxtest::checkPresetsProcess<DelayProcessor>();
}

// shared one-line checks
OFX_TEST (t16_pan_double_click_is_the_centre)
{
    // The pans are the only -100..100 sliders of this editor: double click = centre.
    Rig rig;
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

OFX_TEST (s01_fuzz) { ofxtest::checkFuzz<DelayProcessor>(); }
OFX_TEST (s02_state) { ofxtest::checkStateRoundTrip<DelayProcessor>(); }
OFX_TEST (s03_mono)
{
    ofxtest::checkMonoSwitch<DelayProcessor>();
    for (int engine = 1; engine < 4; ++engine)
        ofxtest::checkMonoSwitch<DelayProcessor> ("mono", [engine] (Rig& rig) { rig.set (ids::engine, (float) engine); });
}
OFX_TEST (s04_bypass) { ofxtest::checkBypass<DelayProcessor>(); }
OFX_TEST (s05_latency)
{
    ofxtest::checkLatencyMatchesImpulse<DelayProcessor> ([] (Rig& rig) { rig.set (ids::mix, 0.0f); });
}
OFX_TEST (s06_translations)
{
    ofxtest::checkTranslations<DelayProcessor>();
    auto& t = ofx::core::Translations::get();
    t.setLanguage (ofx::Language::Italian, false);
    OFX_CHECK (ofx::tr ("k.time") == "Tempo");
    OFX_CHECK (ofx::tr ("choice.Tape") == "Nastro");
    OFX_CHECK (ofx::tr ("choice.1/8 dotted") == "1/8 puntato");
    t.setLanguage (ofx::Language::English, false);
    OFX_CHECK (ofx::tr ("choice.1/8 dotted") == "1/8 dotted");
}
OFX_TEST (s07_parameter_text) { ofxtest::checkParameterText<DelayProcessor>(); }
OFX_TEST (s08_editor) { ofxtest::checkEditorRenders<DelayProcessor>(); }

// the host resets on transport stop: the next start must not replay audio from before (clicks)
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::delay::DelayProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::delay::DelayProcessor>(); }

// ------------------------------------------------------------------------------ reverse
namespace
{
/** The definition: two grains of `len` samples, half a grain apart, reading backwards under sin^2 windows. */
double mirrored (const Signal& x, int n, int len)
{
    double y = 0.0;
    for (int g = 0; g < 2; ++g)
    {
        const int age = (n + g * (len / 2)) % len;
        const double w = std::sin (3.14159265358979323846 * age / len);
        const int at = n - 2 * age - 1;
        y += w * w * (at >= 0 ? x[(size_t) at] : 0.0f);
    }
    return y;
}

Signal risingChirp (int total, int from, int length, double f0, double f1)
{
    Signal s ((size_t) total, 0.0f);
    double phase = 0.0;
    for (int i = 0; i < length; ++i)
    {
        phase += 2.0 * 3.14159265358979323846 * (f0 + (f1 - f0) * i / length) / sampleRate();
        s[(size_t) (from + i)] = (float) (0.5 * std::sin (3.14159265358979323846 * i / length) * std::sin (phase));
    }
    return s;
}
} // namespace

OFX_TEST (reverse_plays_the_repeat_backwards_at_the_set_time)
{
    MockPlayHead head;
    head.bpm = 120.0;
    for (int engine : { (int) kSingle, (int) kPingPong })
        for (bool synced : { false, true })
        {
            Rig rig;
            wetOnly (rig, engine);
            rig.set (ids::reverse, 1.0f);
            rig.set (ids::time, 200.0f);
            rig.set (ids::sync, synced ? 10.0f : 0.0f); // 1/8 at 120 BPM = 250 ms
            rig.proc.setPlayHead (&head);
            const int len = (int) std::lround ((synced ? 0.25 : 0.2) * sampleRate());
            const Signal in = risingChirp (samples (1.5), len / 4, len / 2, 200.0, 2000.0);
            const auto out = rig.run (in, 333);
            rig.proc.setPlayHead (nullptr);
            double worst = 0.0;
            for (int n = 0; n < (int) out.l.size(); ++n)
                worst = std::max (worst, std::abs (out.l[(size_t) n] - mirrored (in, n, len)));
            OFX_CHECK (worst < 2.0e-2);
            std::printf ("    reverse, engine %d, %d samples: error %.2e\n", engine, len, worst);
        }
    // a rising ramp comes back falling
    Rig rig;
    wetOnly (rig);
    rig.set (ids::reverse, 1.0f);
    rig.set (ids::time, 200.0f);
    const int len = samplesFor (200.0);
    Signal ramp ((size_t) (4 * len));
    for (size_t i = 0; i < ramp.size(); ++i)
        ramp[i] = (float) (0.5 * (double) i / (double) ramp.size());
    const auto out = rig.run (ramp, 480);
    const size_t mid = (size_t) (2 * len + len / 2); // one grain alone here
    OFX_CHECK (out.l[mid + 20] < out.l[mid - 20]);
}

OFX_TEST (reverse_feedback_stays_bounded)
{
    for (int engine : { (int) kSingle, (int) kPingPong })
        for (float time : { 1.0f, 150.0f, 4000.0f })
        {
            Rig rig;
            rig.set (ids::engine, (float) engine);
            rig.set (ids::reverse, 1.0f);
            rig.set (ids::time, time);
            rig.set (ids::feedback, 110.0f);
            rig.set (ids::mix, 100.0f);
            const auto out = rig.run (ofxtest::noise (samples (10.0), 1.0f, 4), 480);
            OFX_CHECK (ofxtest::isBounded (out.l, 8.0f) && ofxtest::isBounded (out.r, 8.0f));
        }
}

// Freeze with reverse: the frozen loop stays as it is and is played backwards, over and over.
OFX_TEST (reverse_freeze_repeats_the_loop_backwards)
{
    Rig rig;
    wetOnly (rig);
    rig.set (ids::time, 200.0f);
    const int len = samplesFor (200.0);
    const Signal in = risingChirp (2 * len, len, len, 300.0, 1500.0);
    rig.run (in, 480);
    rig.set (ids::freeze, 1.0f);
    rig.set (ids::reverse, 1.0f);
    const auto out = rig.run (ofxtest::silence (20 * len), 480);
    double worst = 0.0;
    for (int n = 2 * len; n < 19 * len; ++n)
        worst = std::max (worst, (double) std::abs (out.l[(size_t) n] - out.l[(size_t) (n + len)]));
    OFX_CHECK (worst < 2.0e-2);
    const double first = ofxtest::rmsLinear (out.l, (size_t) (2 * len), (size_t) (3 * len));
    const double last = ofxtest::rmsLinear (out.l, (size_t) (18 * len), (size_t) (19 * len));
    OFX_CHECK (first > 0.1 && std::abs (last - first) < 0.02 * first);
    // switching reverse off gives the same loop forwards, untouched
    rig.set (ids::reverse, 0.0f);
    const auto forwards = rig.run (ofxtest::silence (6 * len), 480);
    // the same as a loop that was never played backwards
    Rig plain;
    wetOnly (plain);
    plain.set (ids::time, 200.0f);
    plain.run (in, 480);
    plain.set (ids::freeze, 1.0f);
    plain.run (ofxtest::silence (20 * len), 480);
    const auto same = plain.run (ofxtest::silence (6 * len), 480);
    double differs = 0.0;
    for (size_t i = (size_t) len; i < same.l.size(); ++i)
        differs = std::max (differs, (double) std::abs (same.l[i] - forwards.l[i]));
    OFX_CHECK (differs < 1.0e-6);
}

OFX_TEST (reverse_switching_is_click_free_and_single_only)
{
    Rig rig;
    rig.set (ids::mix, 100.0f);
    rig.set (ids::feedback, 0.0f);
    rig.set (ids::time, 137.0f);
    const int n = samples (0.5);
    const auto tone = ofxtest::sine (n * 6, 330.0, -6.0);
    const double slope = 0.501 * 6.2832 * 330.0 / sampleRate();
    for (int part = 0; part < 6; ++part)
    {
        rig.set (ids::reverse, part % 2 == 1 ? 1.0f : 0.0f);
        const auto out = rig.run (Signal (tone.begin() + part * n, tone.begin() + (part + 1) * n), 480);
        if (part > 0) // the first repeat is still arriving in part 0
            for (size_t i = 1; i < out.l.size(); ++i)
                if (std::abs (out.l[i] - out.l[i - 1]) > 1.5 * slope)
                {
                    OFX_CHECK (false && "click");
                    break;
                }
    }
    // the multi-tap and multiband engines ignore the switch
    for (int engine : { (int) kMultiTap, (int) kMultiband })
    {
        Rig a, b;
        wetOnly (a, engine);
        wetOnly (b, engine);
        b.set (ids::reverse, 1.0f);
        const auto x = ofxtest::noise (samples (1.0), 0.3f, 8);
        OFX_CHECK (a.run (x).l == b.run (x).l);
    }
}

// ------------------------------------------------------------------------------ mouse clicks on the switches
namespace
{
juce::Button* findButton (juce::Component& parent, const juce::String& text)
{
    for (auto* child : parent.getChildren())
    {
        if (auto* b = dynamic_cast<juce::Button*> (child))
            if (b->getButtonText() == text)
                return b;
        if (auto* found = findButton (*child, text))
            return found;
    }
    return nullptr;
}

/** A left click in the middle of the button, which must be what the editor shows at that point. */
void click (juce::AudioProcessorEditor& editor, const juce::String& text)
{
    auto* button = findButton (editor, text);
    OFX_CHECK (button != nullptr);
    if (button == nullptr)
        return;
    const auto centre = button->getLocalBounds().getCentre();
    OFX_CHECK (editor.getComponentAt (editor.getLocalPoint (button, centre)) == button);
    const auto now = juce::Time::getCurrentTime();
    const juce::MouseEvent e (juce::Desktop::getInstance().getMainMouseSource(), centre.toFloat(),
                              juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier), 0.5f, 0.0f, 0.0f, 0.0f, 0.0f,
                              button, button, now, centre.toFloat(), now, 1, false);
    juce::Component& target = *button;
    target.mouseDown (e);
    target.mouseUp (e);
}
} // namespace

OFX_TEST (reverse_switch_by_mouse_click)
{
    Rig rig;
    std::unique_ptr<juce::AudioProcessorEditor> editor (rig.proc.createEditor());
    editor->setVisible (true);
    click (*editor, "Reverse");
    OFX_CHECK (rig.get (ids::reverse) == 1.0f);
    click (*editor, "Reverse");
    OFX_CHECK (rig.get (ids::reverse) == 0.0f);
    // dimmed in the other engines: a click does nothing
    rig.set (ids::engine, (float) kMultiTap);
    dynamic_cast<DelayEditor&> (*editor).refreshFromMeters();
    click (*editor, "Reverse");
    OFX_CHECK (rig.get (ids::reverse) == 0.0f);
}
