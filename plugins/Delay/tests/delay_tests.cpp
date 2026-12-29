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
/** Only the repeats, no feedback, the heads of the machines at the centre. */
void wetOnly (Rig& rig, int engine = kSingle)
{
    rig.set (ids::engine, (float) engine);
    rig.set (ids::mix, 100.0f);
    rig.set (ids::feedback, 0.0f);
    for (int head = 1; head <= kNumHeads; ++head)
        set (rig, ids::headPan (head), 0.0f);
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
    for (int engine = 0; engine < 8; ++engine)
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
    rig.set (ids::modOn, 1.0f);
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
                            "offset", "snap", "fbSource", "split1", "split2", "mono", "bypass", "head1", "head2", "head3", "head4",
                            "modOn", "modMono", "drumRecord", "headLevel1", "headLevel4", "headPan1", "headPan4" };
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
    OFX_CHECK (rig.proc.getPresets().getNumFactory() >= 4 && rig.proc.getPresets().getNumFactory() <= 13);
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
                s->setValue (30.0, juce::sendNotificationSync);
                const auto at = s->getLocalBounds().getCentre().toFloat();
                const auto now = juce::Time::getCurrentTime();
                static_cast<juce::Component*> (s)->mouseDoubleClick ({ juce::Desktop::getInstance().getMainMouseSource(), at,
                                                                      juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier), 0.5f, 0.0f, 0.0f, 0.0f,
                                                                      0.0f, s, s, now, at, now, 2, false });
                OFX_CHECK (s->getValue() == 0.0);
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
    for (int engine = 1; engine < 8; ++engine)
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
    OFX_CHECK (ofx::tr ("choice.Tape Tone") == "Timbro nastro");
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

// ---------------------------------------------------------------------------------------- tape and drum
namespace
{
/** The long record head, and the time that puts the last playback head at `ms` from it. */
void lastHeadAt (Rig& rig, int engine, double ms)
{
    rig.set (ids::time, (float) (ms / lastHeadSpan (engine)));
    rig.set (ids::drumRecord, (float) kRecordLong);
}
} // namespace

OFX_TEST (machine_heads_at_their_ratios)
{
    for (int engine : { (int) kTapeEcho, (int) kDrumEcho, (int) kOilCan })
        for (int off : { 0, 2 }) // 0 = all heads on, 2 = head 2 off
        {
            Rig rig;
            wetOnly (rig, engine);
            lastHeadAt (rig, engine, 600.0);
            if (engine == kDrumEcho) // alternate sides
                for (int head = 1; head <= kNumHeads; ++head)
                    set (rig, ids::headPan (head), head % 2 == 1 ? -50.0f : 50.0f);
            if (off > 0)
                rig.set (ids::headOn (off).c_str(), 0.0f);
            const int pos = 100, heads = headsFor (engine), slack = samplesFor (3.0);
            if (off > heads)
                continue;
            const auto out = rig.run (ofxtest::impulse (samples (1.0), pos, 0.5f), 333);
            double total = 0.0, inside = 0.0;
            for (float v : out.l)
                total += (double) v * v;
            for (int h = 1; h <= heads; ++h)
            {
                // tape and drum count from the long record head
                const double share = engine != kOilCan ? (4.0 + h) / 8.0 : (double) h / heads;
                const int at = pos + samplesFor (600.0 * share);
                const auto from = (size_t) (at - slack), to = (size_t) (at + slack);
                const double peak = ofxtest::peakLinear (out.l, from, to);
                if (h == off)
                    OFX_CHECK (peak < 1.0e-4);
                else
                    OFX_CHECK (peak > (engine == kOilCan ? 0.03 : 0.015) * 44100.0 / sampleRate()); // the tone low-pass spreads an impulse over more samples
                for (size_t i = from; i < to; ++i)
                    inside += (double) out.l[i] * out.l[i];
                if (engine == kDrumEcho && h != off) // alternate sides
                {
                    const double right = ofxtest::peakLinear (out.r, from, to);
                    OFX_CHECK (h % 2 == 1 ? peak > 1.2 * right : right > 1.2 * peak);
                }
            }
            if (engine != kOilCan) // the disc keeps a residue of the previous turn
                OFX_CHECK (total > 0.0 && inside > 0.98 * total);
        }
}

OFX_TEST (machine_feedback_bounded_and_freeze_holds)
{
    for (int engine : { (int) kTapeEcho, (int) kDrumEcho, (int) kOilCan })
    {
        Rig loud;
        wetOnly (loud, engine);
        loud.set (ids::time, 100.0f);
        loud.set (ids::feedback, 110.0f);
        const auto big = loud.run (ofxtest::noise (samples (10.0), 1.0f, 4), 480);
        const double peak = ofxtest::peakLinear (big.l, 0, big.l.size());
        OFX_CHECK (std::isfinite (peak) && peak < 8.0);

        Rig rig;
        wetOnly (rig, engine);
        lastHeadAt (rig, engine, 200.0);
        rig.run (ofxtest::sine (samples (0.4), 300.0, -6.0), 480);
        rig.set (ids::freeze, 1.0f);
        const auto out = rig.run (ofxtest::silence (samples (4.0)), 480);
        const double early = ofxtest::rmsLinear (out.l, (size_t) samples (0.4), (size_t) samples (0.8));
        const double late = ofxtest::rmsLinear (out.l, (size_t) samples (3.4), (size_t) samples (3.8));
        std::printf ("    freeze, engine %d: rms %.3f -> %.3f\n", engine, early, late);
        OFX_CHECK (early > 0.05 && late > 0.8 * early && late < 1.2 * early);

        Rig frozen; // frozen from the very first block
        wetOnly (frozen, engine);
        frozen.set (ids::freeze, 1.0f);
        const auto quiet = frozen.run (ofxtest::noise (samples (0.3), 0.5f, 5), 480);
        OFX_CHECK (std::isfinite (ofxtest::peakLinear (quiet.l, 0, quiet.l.size())));
        OFX_CHECK (std::isfinite (frozen.proc.getMachinePhase()));
    }
}

OFX_TEST (machine_head_switch_is_click_free)
{
    for (int engine : { (int) kTapeEcho, (int) kDrumEcho, (int) kOilCan })
    {
        Rig rig;
        wetOnly (rig, engine);
        rig.set (ids::time, 300.0f);
        const auto tone = ofxtest::sine (samples (4.0), 220.0, -6.0);
        const size_t n = tone.size() / 4;
        auto step = [&] (size_t part)
        {
            const auto out = rig.run (Signal (tone.begin() + (long) (part * n), tone.begin() + (long) ((part + 1) * n)), 480);
            double worst = 0.0;
            for (size_t i = 1; i < out.l.size(); ++i)
                worst = std::max (worst, std::abs ((double) out.l[i] - out.l[i - 1]));
            return worst;
        };
        step (0);
        const double steady = step (1);
        rig.set (ids::headOn (2).c_str(), 0.0f);
        const double switching = step (2);
        // equally spaced heads can cancel a tone: compare with the settled level on both sides
        OFX_CHECK (switching < 2.0 * std::max (steady, step (3)));
    }
}

OFX_TEST (machine_position_and_surface)
{
    for (int engine : { (int) kTapeEcho, (int) kDrumEcho, (int) kOilCan })
    {
        Rig rig;
        wetOnly (rig, engine);
        lastHeadAt (rig, engine, 400.0);
        // the time of the last head (plus a sample) turns the machine by the position of the last head
        rig.run (ofxtest::impulse (samplesFor (400.0) + 1, 0, 1.0f), 480);
        const double phase = rig.proc.getMachinePhase();
        OFX_CHECK_NEAR (phase, kLastHeadPos, 1.0e-3);
        double under = phase - kLastHeadPos;
        under -= std::floor (under);
        const int segment = (int) (under * kNumSurfaceSegments) % kNumSurfaceSegments;
        OFX_CHECK (rig.proc.getSurfaceLevel (segment) > 0.02f);
        OFX_CHECK (rig.proc.getSurfaceLevel ((segment + kNumSurfaceSegments / 2) % kNumSurfaceSegments) < 1.0e-3f);
    }
}

OFX_TEST (machine_switching_leaves_other_engines_alone)
{
    const auto x = ofxtest::noise (samples (1.0), 0.5f, 12);
    for (int engine : { (int) kSingle, (int) kPingPong, (int) kMultiTap, (int) kMultiband })
        for (int machine : { (int) kTapeEcho, (int) kDrumEcho, (int) kOilCan, (int) kDiffuse })
        {
            Rig fresh, used;
            used.set (ids::engine, (float) machine);
            used.run (x, 480);
            fresh.set (ids::engine, (float) engine);
            used.set (ids::engine, (float) engine);
            const auto a = fresh.run (x, 480);
            const auto b = used.run (x, 480);
            OFX_CHECK (a.l == b.l);
        }
}

OFX_TEST (machine_editor_renders)
{
    Rig rig;
    std::unique_ptr<juce::AudioProcessorEditor> editor (rig.proc.createEditor());
    editor->setVisible (true);
    auto& ed = dynamic_cast<DelayEditor&> (*editor);
    for (int engine : { (int) kTapeEcho, (int) kDrumEcho, (int) kOilCan })
    {
        rig.set (ids::engine, (float) engine);
        rig.run (ofxtest::noise (samples (0.5), 0.5f, 3), 480);
        ed.refreshFromMeters();
        auto* first = findButton (*editor, "Head 1");
        auto* fourth = findButton (*editor, "Head 4");
        OFX_CHECK (first != nullptr && fourth != nullptr);
        if (first == nullptr || fourth == nullptr)
            return;
        auto* third = findButton (*editor, "Head 3");
        OFX_CHECK (first->getParentComponent()->isVisible());
        OFX_CHECK (third != nullptr && third->getParentComponent()->isVisible() == (engine != kOilCan));
        OFX_CHECK (fourth->getParentComponent()->isVisible() == (engine != kOilCan));
        OFX_CHECK (editor->createComponentSnapshot (editor->getLocalBounds()).isValid());
    }
}

// ---------------------------------------------------------------------------- drum heads and record heads
namespace
{
/** Wet drum, the last head at 600 ms from the long record head, all heads at full volume, no feedback. */
void drumAt (Rig& rig, int record)
{
    wetOnly (rig, kDrumEcho);
    lastHeadAt (rig, kDrumEcho, 600.0);
    rig.set (ids::drumRecord, (float) record);
    for (int head = 1; head <= 4; ++head)
        set (rig, ids::headLevel (head), 100.0f);
}

double headTimeMs (int head, int record) { return 600.0 * (head + (record == kRecordShort ? 0 : 4)) / 8.0; }

double peakAround (const Signal& s, double ms, int pos = 100)
{
    const int at = pos + samplesFor (ms), slack = samplesFor (3.0);
    return ofxtest::peakLinear (s, (size_t) (at - slack), (size_t) (at + slack));
}

double largestStep (const Signal& s)
{
    double worst = 0.0;
    for (size_t i = 1; i < s.size(); ++i)
        worst = std::max (worst, std::abs ((double) s[i] - s[i - 1]));
    return worst;
}
} // namespace

OFX_TEST (drum_heads_from_the_long_and_short_record_heads)
{
    for (int record : { (int) kRecordShort, (int) kRecordLong })
    {
        Rig rig;
        drumAt (rig, record);
        const auto out = rig.run (ofxtest::impulse (samples (1.0), 100, 0.5f), 333);
        double total = 0.0, inside = 0.0;
        for (float v : out.l)
            total += (double) v * v;
        for (int h = 1; h <= 4; ++h)
        {
            OFX_CHECK (peakAround (out.l, headTimeMs (h, record)) > 0.01);
            const int at = 100 + samplesFor (headTimeMs (h, record)), slack = samplesFor (3.0);
            for (int i = at - slack; i < at + slack; ++i)
                inside += (double) out.l[(size_t) i] * out.l[(size_t) i];
        }
        OFX_CHECK (total > 0.0 && inside > 0.98 * total);
    }
}

OFX_TEST (drum_volume_and_pan_per_head)
{
    const auto in = ofxtest::impulse (samples (1.0), 100, 0.5f);
    for (int head = 1; head <= 4; ++head)
    {
        auto run = [&] (float level, float pan)
        {
            Rig rig;
            drumAt (rig, kRecordLong);
            set (rig, ids::headLevel (head), level);
            set (rig, ids::headPan (head), pan);
            return rig.run (in, 333);
        };
        const double at = headTimeMs (head, kRecordLong);
        const auto centre = run (100.0f, 0.0f), half = run (50.0f, 0.0f), none = run (0.0f, 0.0f);
        const auto left = run (100.0f, -100.0f), right = run (100.0f, 100.0f);
        const double full = peakAround (centre.l, at);
        OFX_CHECK_NEAR (peakAround (centre.r, at), full, 1.0e-6);
        OFX_CHECK_NEAR (peakAround (half.l, at), 0.5 * full, 1.0e-6);
        OFX_CHECK (peakAround (none.l, at) < 1.0e-6 && peakAround (none.r, at) < 1.0e-6);
        OFX_CHECK (peakAround (left.r, at) < 1.0e-6 && peakAround (left.l, at) > 1.4 * full);
        OFX_CHECK (peakAround (right.l, at) < 1.0e-6 && peakAround (right.r, at) > 1.4 * full);
        const int other = head == 1 ? 2 : 1; // the other heads are as they were
        OFX_CHECK_NEAR (peakAround (none.l, headTimeMs (other, kRecordLong)),
                        peakAround (centre.l, headTimeMs (other, kRecordLong)), 1.0e-6);
    }
    Rig mute;
    drumAt (mute, kRecordShort);
    mute.set (ids::feedback, 110.0f);
    for (int head = 1; head <= 4; ++head)
        set (mute, ids::headLevel (head), 0.0f);
    const auto silent = mute.run (ofxtest::noise (samples (1.5), 0.5f, 4), 480);
    OFX_CHECK (ofxtest::peakLinear (silent.l, 0, silent.l.size()) == 0.0);
    OFX_CHECK (ofxtest::peakLinear (silent.r, 0, silent.r.size()) == 0.0);
}

OFX_TEST (tape_short_and_long_record_heads)
{
    Rig defaults;
    OFX_CHECK (defaults.get (ids::drumRecord) == (float) kRecordShort);
    for (int record : { (int) kRecordShort, (int) kRecordLong })
    {
        Rig rig;
        wetOnly (rig, kTapeEcho);
        rig.set (ids::time, 300.0f);
        rig.set (ids::drumRecord, (float) record);
        const auto out = rig.run (ofxtest::impulse (samples (1.5), 100, 0.5f), 333);
        double total = 0.0, inside = 0.0;
        for (float v : out.l)
            total += (double) v * v;
        for (int h = 1; h <= 4; ++h)
        {
            const double at = 150.0 * (h + (record == kRecordLong ? 4 : 0));
            OFX_CHECK (peakAround (out.l, at) > 0.015 * 44100.0 / sampleRate());
            const int middle = 100 + samplesFor (at), slack = samplesFor (4.0);
            for (int i = middle - slack; i < middle + slack; ++i)
                inside += (double) out.l[(size_t) i] * out.l[(size_t) i];
        }
        OFX_CHECK (inside > 0.97 * total);

        // the picture: the sound starts at the record head in use and is under the first head when it is heard
        Rig drawn;
        wetOnly (drawn, kTapeEcho);
        drawn.set (ids::time, 300.0f);
        drawn.set (ids::drumRecord, (float) record);
        drawn.run (ofxtest::impulse (samplesFor (record == kRecordLong ? 750.0 : 150.0) + 1, 0, 1.0f), 480);
        double under = drawn.proc.getMachinePhase() - kLastHeadPos * 5.0 / 8.0;
        under -= std::floor (under);
        float level = 0.0f;
        for (int k = -1; k <= 1; ++k)
            level = std::max (level, drawn.proc.getSurfaceLevel (((int) (under * kNumSurfaceSegments) + k + kNumSurfaceSegments) % kNumSurfaceSegments));
        OFX_CHECK (level > 0.02f);
    }
    // the switch is click free
    Rig rig;
    wetOnly (rig, kTapeEcho);
    rig.set (ids::time, 110.0f);
    const auto tone = ofxtest::sine (samples (6.0), 220.0, -6.0);
    const size_t n = tone.size() / 6;
    double steps[6];
    for (size_t part = 0; part < 6; ++part)
    {
        if (part == 2 || part == 4)
            rig.set (ids::drumRecord, part == 2 ? 1.0f : 0.0f);
        steps[part] = largestStep (rig.run (Signal (tone.begin() + (long) (part * n), tone.begin() + (long) ((part + 1) * n)), 480).l);
    }
    const double steady = std::max ({ steps[1], steps[3], steps[5] });
    OFX_CHECK (steady > 5.0e-3 && steps[2] < 1.5 * steady && steps[4] < 1.5 * steady);
}

OFX_TEST (tape_volume_and_pan_per_head)
{
    const auto in = ofxtest::impulse (samples (1.0), 100, 0.5f);
    auto run = [&] (int head, float level, float pan)
    {
        Rig rig;
        wetOnly (rig, kTapeEcho);
        rig.set (ids::time, 300.0f);
        set (rig, ids::headLevel (head), level);
        set (rig, ids::headPan (head), pan);
        return rig.run (in, 333);
    };
    for (int head = 1; head <= 4; ++head)
    {
        const double at = 150.0 * head;
        const auto centre = run (head, 80.0f, 0.0f), half = run (head, 40.0f, 0.0f), none = run (head, 0.0f, 0.0f);
        const auto left = run (head, 80.0f, -100.0f), right = run (head, 80.0f, 100.0f);
        const double full = peakAround (centre.l, at);
        OFX_CHECK (centre.l == centre.r && full > 1.0e-3);
        OFX_CHECK_NEAR (peakAround (half.l, at), 0.5 * full, 1.0e-6);
        OFX_CHECK (peakAround (none.l, at) < 1.0e-6 && peakAround (none.r, at) < 1.0e-6);
        OFX_CHECK (peakAround (left.r, at) < 1.0e-6 && peakAround (left.l, at) > 1.4 * full);
        OFX_CHECK (peakAround (right.l, at) < 1.0e-6 && peakAround (right.r, at) > 1.4 * full);
        const double other = head == 1 ? 300.0 : 150.0;
        OFX_CHECK_NEAR (peakAround (none.l, other), peakAround (centre.l, other), 1.0e-6);
    }
}

/** Tape and drum share the panel at the right of the machine: changing the engine keeps every value and shows it. */
OFX_TEST (tape_and_drum_share_the_head_panel)
{
    Rig rig;
    for (int head = 1; head <= 4; ++head)
        OFX_CHECK (rig.get (ids::headPan (head).c_str()) == (head % 2 == 1 ? -50.0f : 50.0f));
    std::unique_ptr<juce::AudioProcessorEditor> editor (rig.proc.createEditor());
    editor->setVisible (true);
    auto& ed = dynamic_cast<DelayEditor&> (*editor);
    auto shown = [&]
    {
        std::vector<double> values;
        std::function<void (juce::Component&)> visit = [&] (juce::Component& c)
        {
            for (auto* child : c.getChildren())
                if (child->isVisible())
                {
                    if (auto* slider = dynamic_cast<juce::Slider*> (child))
                        values.push_back (slider->getValue());
                    else if (auto* box = dynamic_cast<juce::ComboBox*> (child))
                        values.push_back (box->getSelectedItemIndex());
                    visit (*child);
                }
        };
        visit (*editor);
        return values;
    };
    rig.set (ids::engine, (float) kDrumEcho);
    rig.set (ids::drumRecord, (float) kRecordLong);
    set (rig, ids::headOn (3), 0.0f);
    for (int head = 1; head <= 4; ++head)
    {
        set (rig, ids::headLevel (head), 11.0f * (float) head);
        set (rig, ids::headPan (head), -70.0f + 13.0f * (float) head);
    }
    ed.refreshFromMeters();
    auto drum = shown();
    for (int engine : { (int) kTapeEcho, (int) kDrumEcho })
    {
        rig.set (ids::engine, (float) engine);
        ed.refreshFromMeters();
        const auto now = shown();
        for (int head = 1; head <= 4; ++head)
        {
            OFX_CHECK (rig.get (ids::headLevel (head).c_str()) == 11.0f * (float) head);
            OFX_CHECK (rig.get (ids::headPan (head).c_str()) == -70.0f + 13.0f * (float) head);
            OFX_CHECK (std::count (now.begin(), now.end(), 11.0 * head) >= 1 && std::count (now.begin(), now.end(), -70.0 + 13.0 * head) >= 1);
        }
        OFX_CHECK (rig.get (ids::drumRecord) == (float) kRecordLong && rig.get (ids::headOn (3).c_str()) == 0.0f);
        // the same controls are on screen: only the menu of the engine differs
        int different = now.size() == drum.size() ? 0 : 100;
        for (size_t i = 0; i < std::min (now.size(), drum.size()); ++i)
            different += now[i] != drum[i] ? 1 : 0;
        OFX_CHECK (different == (engine == kTapeEcho ? 1 : 0));
    }
}

OFX_TEST (drum_bounded_and_frozen_with_both_record_heads)
{
    for (int record : { (int) kRecordShort, (int) kRecordLong })
    {
        Rig loud;
        wetOnly (loud, kDrumEcho);
        loud.set (ids::time, 100.0f);
        loud.set (ids::feedback, 110.0f);
        loud.set (ids::drumRecord, (float) record);
        for (int head = 1; head <= 4; ++head)
            set (loud, ids::headPan (head), -100.0f);
        const auto big = loud.run (ofxtest::noise (samples (10.0), 1.0f, 4), 480);
        const double peak = ofxtest::peakLinear (big.l, 0, big.l.size());
        OFX_CHECK (std::isfinite (peak) && peak < 8.0);

        Rig rig;
        wetOnly (rig, kDrumEcho);
        lastHeadAt (rig, kDrumEcho, 200.0);
        rig.set (ids::drumRecord, (float) record);
        rig.run (ofxtest::sine (samples (0.4), 300.0, -6.0), 480);
        rig.set (ids::freeze, 1.0f);
        const auto out = rig.run (ofxtest::silence (samples (4.0)), 480);
        const double early = ofxtest::rmsLinear (out.l, (size_t) samples (0.4), (size_t) samples (0.8));
        const double late = ofxtest::rmsLinear (out.l, (size_t) samples (3.4), (size_t) samples (3.8));
        std::printf ("    drum freeze, record head %d: rms %.3f -> %.3f\n", record, early, late);
        OFX_CHECK (early > 0.05 && late > 0.8 * early && late < 1.2 * early);
        // and switching the record head while frozen keeps the loop going
        rig.set (ids::drumRecord, (float) (1 - record));
        const auto other = rig.run (ofxtest::silence (samples (3.0)), 480);
        const double after = ofxtest::rmsLinear (other.l, (size_t) samples (2.0), (size_t) samples (3.0));
        OFX_CHECK (after > 0.4 * early && after < 1.6 * early);

        // the frozen loop is as long as the time of the last head: all of the time, or half of it
        Rig loop;
        drumAt (loop, record);
        for (int head = 1; head <= 3; ++head)
            set (loop, ids::headOn (head), 0.0f);
        loop.run (ofxtest::impulse (samples (0.15), 0, 0.9f), 480);
        loop.set (ids::freeze, 1.0f);
        const auto turns = loop.run (ofxtest::silence (samples (2.0)), 480);
        const double length = headTimeMs (4, record);
        for (int k = 1; k <= 3; ++k)
        {
            const double at = k * length - 150.0; // ms after the freeze
            const size_t from = (size_t) samplesFor (at - 4.0 * k), to = (size_t) samplesFor (at + 4.0 * k);
            OFX_CHECK (ofxtest::peakLinear (turns.l, from, to) > 0.02);
            const size_t between = (size_t) samplesFor (at + 0.5 * length);
            OFX_CHECK (ofxtest::peakLinear (turns.l, between - (size_t) samplesFor (20.0), between) < 0.005);
        }
    }
}

OFX_TEST (drum_record_head_switch_is_click_free)
{
    Rig rig;
    wetOnly (rig, kDrumEcho);
    // 250 ms: the heads do not cancel a 220 Hz tone, and the two record heads hear it in antiphase
    lastHeadAt (rig, kDrumEcho, 250.0);
    const auto tone = ofxtest::sine (samples (4.0), 220.0, -6.0);
    const size_t n = tone.size() / 4;
    auto step = [&] (size_t part)
    { return largestStep (rig.run (Signal (tone.begin() + (long) (part * n), tone.begin() + (long) ((part + 1) * n)), 480).l); };
    step (0);
    const double onLong = step (1);
    rig.set (ids::drumRecord, (float) kRecordShort);
    const double toShort = step (2);
    const double onShort = step (3);
    OFX_CHECK (std::min (onLong, onShort) > 5.0e-3);
    OFX_CHECK (toShort < 1.5 * std::max (onLong, onShort));
}

OFX_TEST (drum_surface_shows_what_each_head_hears)
{
    auto levelBehind = [] (Rig& rig, double turns)
    {
        double at = rig.proc.getMachinePhase() - turns;
        at -= std::floor (at);
        const int segment = (int) (at * kNumSurfaceSegments);
        float level = 0.0f;
        for (int k = -1; k <= 1; ++k)
            level = std::max (level, rig.proc.getSurfaceLevel ((segment + k + kNumSurfaceSegments) % kNumSurfaceSegments));
        return level;
    };
    for (int record : { (int) kRecordShort, (int) kRecordLong })
        for (int head = 1; head <= 4; ++head)
        {
            Rig rig;
            drumAt (rig, record);
            rig.run (ofxtest::impulse (samplesFor (headTimeMs (head, record)) + 1, 0, 1.0f), 480);
            const double headTurns = kLastHeadPos * (4 + head) / 8.0;
            OFX_CHECK (levelBehind (rig, headTurns) > 0.02f);
            OFX_CHECK (levelBehind (rig, headTurns + 0.05) < 1.0e-3f);
        }

    // long, short, long, short: after a turn nothing stays between the two heads, nor past the erase head
    Rig rig;
    drumAt (rig, kRecordLong);
    const auto x = ofxtest::noise (samples (2.0), 0.5f, 3);
    for (int record : { (int) kRecordLong, (int) kRecordShort, (int) kRecordLong, (int) kRecordShort })
    {
        rig.set (ids::drumRecord, (float) record);
        rig.run (x, 480);
        for (double turns : { 0.05, 0.2, 0.33 })
            OFX_CHECK ((levelBehind (rig, turns) > 0.02f) == (record == kRecordLong));
        for (double turns : { 0.45, 0.6, 0.85 })
            OFX_CHECK (levelBehind (rig, turns) > 0.02f);
        OFX_CHECK (levelBehind (rig, 0.95) < 1.0e-3f);
    }
}

OFX_TEST (heads_repeat_like_echoes)
{
    for (int engine : { (int) kTapeEcho, (int) kDrumEcho })
    {
        Rig rig; // everything else as it comes: all heads, short record head, 350 ms
        wetOnly (rig, engine);
        rig.set (ids::feedback, 50.0f);
        for (int head = 1; head <= 4; ++head)
            set (rig, ids::headPan (head), 0.0f);
        const auto out = rig.run (ofxtest::impulse (samples (2.5), 100, 0.5f), 480);
        double echo[13] = {}, inside = 0.0, total = 0.0;
        for (float v : out.l)
            total += (double) v * v;
        for (int k = 1; k <= 12; ++k) // one every half of the time
        {
            const int at = 100 + samplesFor (175.0 * k), slack = samplesFor (4.0);
            for (int i = at - slack; i < at + slack; ++i)
                echo[k] += (double) out.l[(size_t) i] * out.l[(size_t) i];
            inside += echo[k];
            echo[k] = std::sqrt (echo[k]);
        }
        std::printf ("    engine %d, echoes:", engine);
        for (int k = 1; k <= 12; ++k)
            std::printf (" %.1f", 20.0 * std::log10 (echo[k] / echo[1]));
        std::printf (" dB\n");
        OFX_CHECK (inside > 0.97 * total);
        for (int k = 2; k <= 12; ++k)
            OFX_CHECK (echo[k] < 1.03 * echo[k - 1]); // never louder than the one before
    }
    // a tape head alone is as loud whichever it is
    double level[4];
    for (int alone = 1; alone <= 4; ++alone)
    {
        Rig rig;
        wetOnly (rig, kTapeEcho);
        for (int head = 1; head <= 4; ++head)
            set (rig, ids::headOn (head), head == alone ? 1.0f : 0.0f);
        const auto out = rig.run (ofxtest::sine (samples (2.0), 220.0, -20.0), 480);
        level[alone - 1] = ofxtest::rmsLinear (out.l, (size_t) samples (1.5), (size_t) samples (2.0));
    }
    for (double v : level)
        OFX_CHECK_NEAR (v / level[0], 1.0, 0.02);
    // beyond the length of the lines the heads keep their distances
    OFX_CHECK (machineTimeMs (kDrumEcho, 4000.0, kRecordLong) == 2000.0 && machineTimeMs (kTapeEcho, 4000.0, kRecordShort) == 4000.0
               && machineTimeMs (kDrumEcho, 350.0, kRecordLong) == 350.0 && machineTimeMs (kOilCan, 4000.0, kRecordLong) == 4000.0);
    Rig slow;
    wetOnly (slow, kDrumEcho);
    slow.set (ids::time, 4000.0f);
    slow.set (ids::drumRecord, (float) kRecordLong);
    const auto late = slow.run (ofxtest::impulse (samples (8.2), 100, 0.5f), 480);
    for (double ms : { 5000.0, 6000.0, 7000.0, 8000.0 })
        OFX_CHECK (peakAround (late.l, ms) > 3.0e-3);
}

// ---------------------------------------------------------------------------- modulation switch
namespace
{
void setDepths (Rig& rig, float on, float depth)
{
    rig.set (ids::modOn, on);
    rig.set (ids::modDepth, depth);
    for (int k = 1; k <= kNumBands; ++k)
        set (rig, ids::bandModDepth (k), depth);
}
} // namespace

OFX_TEST (modulation_off_is_no_modulation_and_on_is_heard_in_every_engine)
{
    const auto x = ofxtest::noise (samples (1.0), 0.3f, 9);
    for (int engine = 0; engine < 8; ++engine)
    {
        Rig off, none, on;
        for (auto* rig : { &off, &none, &on })
        {
            wetOnly (*rig, engine);
            rig->set (ids::time, 100.0f);
        }
        setDepths (off, 0.0f, 8.0f);
        setDepths (none, 1.0f, 0.0f);
        setDepths (on, 1.0f, 8.0f);
        const auto a = off.run (x, 480), b = none.run (x, 480), c = on.run (x, 480);
        OFX_CHECK (a.l == b.l && a.r == b.r);
        OFX_CHECK (a.l != c.l);
    }
    Rig defaults;
    OFX_CHECK (defaults.get (ids::modOn) == 0.0f);
    OFX_CHECK_NEAR (defaults.get (ids::modDepth), 2.0f, 1.0e-6);
}

OFX_TEST (modulation_switch_is_click_free)
{
    for (int engine : { (int) kSingle, (int) kMultiTap, (int) kMultiband, (int) kTapeEcho, (int) kDrumEcho })
    {
        Rig rig;
        wetOnly (rig, engine);
        rig.set (ids::time, 100.0f);
        setDepths (rig, 0.0f, 2.0f);
        const auto tone = ofxtest::sine (samples (8.0), 220.0, -12.0);
        const size_t n = tone.size() / 8;
        size_t part = 0;
        auto step = [&]
        {
            const auto out = rig.run (Signal (tone.begin() + (long) (part * n), tone.begin() + (long) ((part + 1) * n)), 480);
            ++part;
            return largestStep (out.l);
        };
        step();
        const double plain = step();
        rig.set (ids::modOn, 1.0f);
        const double switching = step();
        const double moving = std::max (step(), step());
        rig.set (ids::modOn, 0.0f);
        const double back = step();
        OFX_CHECK (switching < 1.5 * std::max (plain, moving));
        OFX_CHECK (back < 1.5 * std::max (plain, moving));
    }
}

namespace
{
/** How much the level of a 1 kHz tone moves (dB) in the mono sum of the wet signal: a moving comb filter
    between left and right is a flanger. */
template <typename Stereo>
double monoSumSwing (const Stereo& out, size_t from)
{
    const size_t n = samples (0.01);
    double low = 1.0e9, high = 1.0e-9;
    for (size_t i = from; i + n <= out.l.size(); i += n)
    {
        double sum = 0.0;
        for (size_t k = i; k < i + n; ++k)
            sum += std::pow (0.5 * ((double) out.l[k] + (double) out.r[k]), 2.0);
        low = std::min (low, sum);
        high = std::max (high, sum);
    }
    return 10.0 * std::log10 (high / std::max (1.0e-12, low));
}
} // namespace

OFX_TEST (mono_modulation_does_not_flange_the_mono_sum)
{
    const auto tone = ofxtest::sine (samples (5.0), 1000.0, -12.0);
    for (int engine : { (int) kSingle, (int) kMultiband, (int) kTapeEcho })
    {
        double swing[2];
        for (int mono = 0; mono < 2; ++mono)
        {
            Rig rig;
            wetOnly (rig, engine);
            rig.set (ids::time, 100.0f);
            setDepths (rig, 1.0f, 2.0f);
            rig.set (ids::modMono, (float) mono);
            const auto out = rig.run (tone, 480);
            swing[mono] = monoSumSwing (out, samples (1.0));
            // the bands and the heads interfere among themselves within each channel; the sum adds nothing to it
            OFX_CHECK ((out.l == out.r) == (mono == 1));
        }
        std::printf ("    engine %d: 1 kHz in the mono sum moves by %.1f dB, mono modulation %.1f dB\n", engine, swing[0], swing[1]);
        if (engine == kSingle)
            OFX_CHECK (swing[0] > 10.0 && swing[1] < 0.5);
    }
    // the wow of the tape character is shared too, and the modulation is still there
    Rig tape, still;
    for (auto* rig : { &tape, &still })
    {
        wetOnly (*rig, kSingle);
        rig->set (ids::character, (float) kTape);
        rig->set (ids::modMono, 1.0f);
    }
    setDepths (tape, 1.0f, 2.0f);
    const auto a = tape.run (tone, 480), b = still.run (tone, 480);
    OFX_CHECK (a.l == a.r && b.l == b.r && a.l != b.l);
}

OFX_TEST (mono_modulation_switch_is_click_free)
{
    Rig rig;
    wetOnly (rig, kSingle);
    rig.set (ids::time, 100.0f);
    setDepths (rig, 1.0f, 5.0f);
    const auto tone = ofxtest::sine (samples (6.0), 220.0, -12.0);
    const size_t n = tone.size() / 6;
    double steps[6];
    for (size_t part = 0; part < 6; ++part)
    {
        if (part == 3 || part == 4)
            rig.set (ids::modMono, part == 3 ? 1.0f : 0.0f);
        steps[part] = largestStep (rig.run (Signal (tone.begin() + (long) (part * n), tone.begin() + (long) ((part + 1) * n)), 480).r);
    }
    const double plain = std::max (steps[1], steps[2]);
    OFX_CHECK (steps[3] < 1.2 * plain && steps[4] < 1.2 * plain);
}

OFX_TEST (presets_modulate_only_where_they_set_a_depth)
{
    Rig rig;
    auto& presets = rig.proc.getPresets();
    const auto names = presets.getAllNames();
    const juce::StringArray modulated { "Worn Tape Echo", "Split Band Space", "Four Head Tape", "Diffuse Wash", "Bucket Brigade" };
    for (auto& name : modulated)
        OFX_CHECK (names.contains (name));
    for (int i = 0; i < names.size(); ++i)
    {
        OFX_CHECK (presets.loadPreset (i));
        OFX_CHECK ((rig.get (ids::modOn) > 0.5f) == modulated.contains (names[i]));
        if (names[i] == "Magnetic Drum Echo")
        {
            OFX_CHECK (rig.get (ids::drumRecord) == (float) kRecordShort);
            OFX_CHECK_NEAR (rig.get (ids::time), 300.0f, 0.01);
        }
    }
}

OFX_TEST (drum_controls_in_both_languages)
{
    auto& translations = ofx::core::Translations::get();
    for (auto language : { ofx::Language::English, ofx::Language::Italian })
    {
        translations.setLanguage (language, false);
        Rig rig;
        std::unique_ptr<juce::AudioProcessorEditor> editor (rig.proc.createEditor());
        editor->setVisible (true);
        auto& ed = dynamic_cast<DelayEditor&> (*editor);
        const bool it = language == ofx::Language::Italian;
        for (int engine : { (int) kTapeEcho, (int) kDrumEcho })
        {
            rig.set (ids::engine, (float) engine);
            ed.refreshFromMeters();
            auto* head = findButton (*editor, it ? "Testina 4" : "Head 4");
            auto* modulation = findButton (*editor, it ? "Modulazione" : "Modulation");
            OFX_CHECK (head != nullptr && modulation != nullptr);
            const auto picture = editor->createComponentSnapshot (editor->getLocalBounds());
            OFX_CHECK (picture.isValid());
            const auto dir = juce::SystemStats::getEnvironmentVariable ("OFX_SNAPSHOT_DIR", {});
            if (dir.isNotEmpty()) // pictures to look at
            {
                const auto file = juce::File (dir).getChildFile ("delay_engine" + juce::String (engine) + (it ? "_it.png" : "_en.png"));
                file.deleteFile();
                juce::FileOutputStream stream (file);
                juce::PNGImageFormat().writeImageToStream (picture, stream);
            }
        }
        click (*editor, it ? "Modulazione" : "Modulation");
        OFX_CHECK (rig.get (ids::modOn) == 1.0f);
        click (*editor, it ? "Modulazione mono" : "Mono modulation");
        OFX_CHECK (rig.get (ids::modMono) == 1.0f);
        click (*editor, it ? "Testina 2" : "Head 2");
        OFX_CHECK (rig.get (ids::headOn (2).c_str()) == 0.0f);
    }
    translations.setLanguage (ofx::Language::English, false);
}

// ---------------------------------------------------------------------------- BBD, diffuse and oil can
namespace
{
/** Energy of the sample-to-sample difference relative to the energy: larger means brighter. */
double brightness (const Signal& s, size_t from, size_t to)
{
    double diff = 0.0, all = 0.0;
    for (size_t i = from + 1; i < to; ++i)
    {
        diff += ((double) s[i] - s[i - 1]) * ((double) s[i] - s[i - 1]);
        all += (double) s[i] * s[i];
    }
    return diff / std::max (1.0e-30, all);
}
} // namespace

OFX_TEST (bbd_darkens_with_time_stays_silent_and_bounded)
{
    auto bright = [] (float ms)
    {
        Rig rig;
        wetOnly (rig);
        rig.set (ids::character, (float) kBbd);
        rig.set (ids::time, ms);
        const auto out = rig.run (ofxtest::noise (samples (2.0), 0.3f, 7), 480);
        return brightness (out.l, (size_t) samples (1.0), out.l.size());
    };
    const double fast = bright (60.0f), slow = bright (800.0f);
    std::printf ("    BBD brightness: 60 ms %.3f, 800 ms %.3f\n", fast, slow);
    OFX_CHECK (slow < 0.5 * fast);

    Rig quiet;
    wetOnly (quiet);
    quiet.set (ids::character, (float) kBbd);
    const auto none = quiet.run (ofxtest::silence (samples (1.0)), 480);
    OFX_CHECK (ofxtest::peakLinear (none.l, 0, none.l.size()) == 0.0);

    Rig loud;
    wetOnly (loud);
    loud.set (ids::character, (float) kBbd);
    loud.set (ids::time, 100.0f);
    loud.set (ids::feedback, 110.0f);
    const auto big = loud.run (ofxtest::noise (samples (8.0), 1.0f, 4), 480);
    OFX_CHECK (ofxtest::peakLinear (big.l, 0, big.l.size()) < 8.0);
}

/** A burst comes back through the bucket brigade: each repeat adds less dirt than the one before. */
OFX_TEST (bbd_dirt_does_not_build_up_with_the_repeats)
{
    const double hz = 1500.0;
    Rig rig;
    wetOnly (rig);
    rig.set (ids::character, (float) kBbd);
    rig.set (ids::time, 1500.0f);
    rig.set (ids::feedback, 50.0f);
    Signal in ((size_t) samples (7.0), 0.0f);
    const auto burst = ofxtest::sine (samples (1.0), hz, -10.457); // amplitude 0.3
    std::copy (burst.begin(), burst.end(), in.begin());
    const auto out = rig.run (in, 480);
    double first = 0.0, last = 0.0;
    for (int repeat = 1; repeat <= 4; ++repeat)
    {
        const size_t from = (size_t) samples (1.5 * repeat + 0.25), n = (size_t) samples (0.5);
        double total = 0.0, re = 0.0, im = 0.0;
        for (size_t i = 0; i < n; ++i)
        {
            const double v = out.l[from + i], w = 2.0 * ofxtest::kTestPi * hz * (double) i / sampleRate();
            total += v * v;
            re += v * std::cos (w);
            im += v * std::sin (w);
        }
        const double tone = 2.0 * (re * re + im * im) / ((double) n * (double) n);
        const double dirt = 10.0 * std::log10 (std::max (1.0e-12, (total / (double) n - tone) / (0.5 * 0.3 * 0.3)));
        std::printf ("    BBD repeat %d: dirt %.1f dB\n", repeat, dirt);
        if (repeat == 1)
            first = dirt;
        else
            OFX_CHECK (dirt < last);
        last = dirt;
    }
    OFX_CHECK (first < -40.0 && last < first - 6.0);
}

OFX_TEST (diffuse_at_zero_is_single_and_smears_around_the_time)
{
    const auto x = ofxtest::noise (samples (1.0), 0.3f, 5);
    Rig single, zero;
    wetOnly (single, kSingle);
    wetOnly (zero, kDiffuse);
    zero.set (ids::diffusion, 0.0f);
    for (auto* r : { &single, &zero })
    {
        r->set (ids::feedback, 50.0f);
        r->set (ids::time, 300.0f);
    }
    const auto a = single.run (x, 480), b = zero.run (x, 480);
    double worst = 0.0;
    for (size_t i = 0; i < a.l.size(); ++i)
        worst = std::max (worst, std::abs ((double) a.l[i] - b.l[i]));
    OFX_CHECK (worst < 2.0e-3);

    Rig rig;
    wetOnly (rig, kDiffuse);
    rig.set (ids::time, 500.0f);
    rig.set (ids::feedback, 70.0f);
    rig.set (ids::diffusion, 80.0f);
    const auto out = rig.run (ofxtest::impulse (samples (3.0), 0, 1.0f), 480);
    double energy = 0.0, moment = 0.0;
    for (size_t i = 0; i < (size_t) samplesFor (750.0); ++i)
    {
        const double e = (double) out.l[i] * out.l[i] + (double) out.r[i] * out.r[i];
        energy += e;
        moment += e * (double) i;
    }
    const double centre = moment / energy / sampleRate();
    std::printf ("    diffuse: centre of the first repeat %.1f ms\n", 1000.0 * centre);
    OFX_CHECK (std::abs (centre - 0.5) < 0.015);
    // how peaky each repeat is (kurtosis): falls as the diffusers fill the gaps, pass after pass
    auto peaky = [&out] (int repeat)
    {
        const size_t from = (size_t) samplesFor (500.0 * repeat - 200.0), to = (size_t) samplesFor (500.0 * repeat + 200.0);
        double e2 = 0.0, e4 = 0.0;
        for (size_t i = from; i < to; ++i)
        {
            const double v = (double) out.l[i] * out.l[i];
            e2 += v;
            e4 += v * v;
        }
        return (double) (to - from) * e4 / (e2 * e2);
    };
    // two equal passes add some taps coherently, so the second repeat alone can be peakier: every other one falls
    std::printf ("    diffuse: kurtosis %.0f %.0f %.0f %.0f %.0f\n", peaky (1), peaky (2), peaky (3), peaky (4), peaky (5));
    OFX_CHECK (peaky (3) < peaky (1) && peaky (5) < peaky (3) && peaky (4) < peaky (2));
}

OFX_TEST (diffuse_freeze_holds_and_feedback_is_bounded)
{
    Rig rig;
    wetOnly (rig, kDiffuse);
    rig.set (ids::time, 300.0f);
    rig.run (ofxtest::sine (samples (0.6), 300.0, -6.0), 480);
    rig.set (ids::freeze, 1.0f);
    const auto out = rig.run (ofxtest::silence (samples (6.0)), 480);
    auto rms = [&out] (double from) { return ofxtest::rmsLinear (out.l, (size_t) samples (from), (size_t) samples (from + 0.6))
                                             + ofxtest::rmsLinear (out.r, (size_t) samples (from), (size_t) samples (from + 0.6)); };
    std::printf ("    diffuse freeze: %.3f -> %.3f\n", rms (0.6), rms (5.0));
    OFX_CHECK (rms (0.6) > 0.1 && rms (5.0) > 0.8 * rms (0.6) && rms (5.0) < 1.2 * rms (0.6));

    Rig loud;
    wetOnly (loud, kDiffuse);
    loud.set (ids::time, 100.0f);
    loud.set (ids::feedback, 110.0f);
    loud.set (ids::diffusion, 100.0f);
    const auto big = loud.run (ofxtest::noise (samples (8.0), 1.0f, 4), 480);
    const double peak = ofxtest::peakLinear (big.l, 0, big.l.size());
    std::printf ("    diffuse at 110 %%: peak %.2f\n", peak);
    OFX_CHECK (std::isfinite (peak) && peak < 12.0);
}

OFX_TEST (oil_can_residue_decays_and_pitch_is_unchanged_on_average)
{
    Rig rig;
    wetOnly (rig, kOilCan);
    rig.set (ids::time, 300.0f);
    const auto out = rig.run (ofxtest::impulse (samples (4.0), 0, 1.0f), 480);
    const double first = ofxtest::peakLinear (out.l, (size_t) samplesFor (250.0), (size_t) samplesFor (350.0));
    const double residue = ofxtest::peakLinear (out.l, (size_t) samplesFor (400.0), (size_t) samplesFor (900.0));
    const double late = ofxtest::peakLinear (out.l, (size_t) samplesFor (2500.0), out.l.size());
    std::printf ("    oil can: first %.3f, residue %.4f, late %.6f\n", first, residue, late);
    OFX_CHECK (residue > 0.002 && residue < 0.5 * first && late < 0.1 * residue);

    Rig longest; // the residue read reaches beyond the longest delay
    wetOnly (longest, kOilCan);
    longest.set (ids::time, 4000.0f);
    longest.set (ids::feedback, 100.0f);
    const auto big = longest.run (ofxtest::noise (samples (10.0), 1.0f, 4), 480);
    OFX_CHECK (ofxtest::peakLinear (big.l, 0, big.l.size()) < 8.0);

    Rig tone;
    wetOnly (tone, kOilCan);
    tone.set (ids::time, 400.0f);
    const auto y = tone.run (ofxtest::sine (samples (4.0), 500.0, -12.0), 480);
    int crossings = 0;
    const size_t from = (size_t) samples (1.0), to = from + (size_t) samples (1.6); // three turns
    for (size_t i = from + 1; i < to; ++i)
        crossings += (y.l[i - 1] < 0.0f && y.l[i] >= 0.0f) ? 1 : 0;
    OFX_CHECK (std::abs (crossings / 1.6 - 500.0) < 2.0);
}

OFX_TEST (every_engine_renders_and_translates)
{
    Rig rig;
    std::unique_ptr<juce::AudioProcessorEditor> editor (rig.proc.createEditor());
    auto& ed = dynamic_cast<DelayEditor&> (*editor);
    for (int engine = 0; engine < 8; ++engine)
    {
        rig.set (ids::engine, (float) engine);
        ed.refreshFromMeters();
        OFX_CHECK (editor->createComponentSnapshot (editor->getLocalBounds()).isValid());
    }
    for (auto* id : { ids::engine, ids::character })
        for (auto& item : dynamic_cast<juce::AudioParameterChoice&> (*rig.proc.getState().getParameter (id)).choices)
            OFX_CHECK (ofx::tr ("choice." + item) != "choice." + item);
}
