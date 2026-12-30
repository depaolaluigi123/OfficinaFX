// Tests of Officina Feedback (see SPEC.md). Run by CTest at 44.1 and 96 kHz.
#include <ofx/dsp/PitchDetector.h>
#include <ofx/test/ProcessorTests.h>

#include <FeedbackEditor.h>

#include <FeedbackIds.h>
#include <FeedbackProcessor.h>
#include "../../Octaver/src/NoteFollower.h"

using namespace ofx::feedback;
using ofxtest::Rig;
using ofxtest::Signal;

namespace
{
using Plugin = FeedbackProcessor;

/** The pedal of the chain at its default knobs (drive 0.4, feedback 0.5, unison, tone 0.6, level 0.5). */
Signal pedal (const Signal& in)
{
    const double fs = ofxtest::sampleRate();
    ofx::follow::NoteFollower follower;
    follower.prepare (fs);
    const double up = 1.0 - std::exp (-1.0 / (0.005 * fs)), down = 1.0 - std::exp (-1.0 / (0.3 * fs));
    const double g = std::pow (10.0, 1.5 * 0.4), c = std::tan (ofxtest::kTestPi * std::min (1000.0 * std::pow (14.0, 0.6), 0.45 * fs) / fs);
    double hz = 0.0, note = 0.0, held = 0.0, swell = 0.0, phase = 0.0, env = 0.0, z = 0.0, x1 = 0.0;
    Signal out (in.size());
    for (size_t i = 0; i < in.size(); ++i)
    {
        const bool heard = follower.push (in[i]);
        if (heard || (note > 0.0 && follower.silentFor() > 0.06))
        {
            const double now = heard ? follower.hz() : 0.0;
            if (now <= 0.0 || note <= 0.0 || std::abs (std::log2 (now / note)) > 1.0 / 24.0)
            {
                note = now;
                held = 0.0;
            }
            if (now > 0.0)
                hz = now;
        }
        held = note > 0.0 ? held + 1.0 / fs : 0.0;
        swell += held > 0.3 ? (1.0 - swell) / (0.4 * fs) : -swell / (0.1 * fs);
        const double a = std::abs ((double) in[i]);
        env += (a > env ? up : down) * (a - env);
        phase = std::fmod (phase + hz / fs, 1.0);
        const double tail = 0.5 * swell * std::min (env, 0.7) * std::sin (2.0 * ofxtest::kTestPi * phase);
        const double y = std::tanh (in[i] * g) * (0.9 / std::pow (g, 0.6));
        z = c / (1.0 + c) * (y + x1) + (1.0 - c) / (1.0 + c) * z;
        x1 = y;
        out[i] = (float) (z + tail);
    }
    return out;
}

/** The howl alone: the output with the direct sound taken away (drive off, so the direct part is the input). */
Signal howlOnly (Rig<Plugin>& rig, const Signal& in)
{
    rig.set (ids::driveOn, 0.0f);
    auto out = rig.run (in).l;
    for (size_t i = 0; i < out.size(); ++i)
        out[i] -= in[i];
    return out;
}

double pitchOf (const Signal& s, size_t from)
{
    ofx::dsp::PitchDetector d;
    d.prepare (ofxtest::sampleRate(), {});
    double hz = 0.0;
    for (size_t i = from; i < s.size(); ++i)
        if (d.push (s[i] * 10.0) && d.get().voiced)
            hz = d.get().hz;
    return hz;
}

Signal note (double hz, double seconds) { return ofxtest::sine (ofxtest::samples (seconds), hz, -12.0); }

/** Every component of type T below `root`, in the order they were added. */
template <class T>
void findAll (juce::Component& root, std::vector<T*>& found)
{
    for (auto* child : root.getChildren())
    {
        if (auto* wanted = dynamic_cast<T*> (child))
            found.push_back (wanted);
        findAll (*child, found);
    }
}

/** A left-button event on `target` at `at` (its own coordinates), pressed at `down`. */
juce::MouseEvent mouse (juce::Component& target, juce::Point<float> at, juce::Point<float> down, bool dragged = false)
{
    const auto now = juce::Time::getCurrentTime();
    return { juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier),
             0.5f, 0.0f, 0.0f, 0.0f, 0.0f, &target, &target, now, down, now, 1, dragged };
}

void click (juce::Component& target, juce::Point<float> at)
{
    target.mouseDown (mouse (target, at, at));
    target.mouseUp (mouse (target, at, at));
}
} // namespace

OFX_TEST (tone_engine_is_the_pedal)
{
    auto in = note (196.0, 2.0);
    Rig<Plugin> rig;
    const double null = ofxtest::nullDb (rig.run (in).l, pedal (in));
    std::printf ("    null against the pedal %.1f dB\n", null);
    OFX_CHECK (null < -45.0);
}

OFX_TEST (howl_grows_at_the_harmonic)
{
    for (int engine : { kTone, kString })
        for (int harmonic : { kUnison, kOctave, kFifth, kTwoOctaves })
        {
            Rig<Plugin> rig;
            rig.set (ids::engine, (float) engine);
            rig.set (ids::harmonic, (float) harmonic);
            const auto howl = howlOnly (rig, note (196.0, 3.0));
            static constexpr double ratio[4] = { 1.0, 2.0, 1.5, 4.0 };
            const double early = ofxtest::rmsDb (howl, 0, (size_t) ofxtest::samples (0.25));
            const double late = ofxtest::rmsDb (howl, (size_t) ofxtest::samples (2.5));
            const double hz = pitchOf (howl, (size_t) ofxtest::samples (2.0));
            std::printf ("    %s x%.1f: %.1f dB at the start, %.1f dB after 2.5 s, %.1f Hz\n", engine == kTone ? "tone  " : "string",
                         ratio[harmonic], early, late, hz);
            OFX_CHECK (early < -80.0 && late > -40.0);
            OFX_CHECK (std::abs (1200.0 * std::log2 (hz / (196.0 * ratio[harmonic]))) < 30.0);
        }
}

OFX_TEST (silence_gives_silence_and_the_howl_ends)
{
    for (int engine : { kTone, kString })
    {
        Rig<Plugin> rig;
        rig.set (ids::engine, (float) engine);
        rig.set (ids::amount, 100.0f);
        OFX_CHECK (ofxtest::peakLinear (rig.run (ofxtest::silence (ofxtest::samples (1.0))).l) == 0.0);
        rig.run (note (110.0, 2.0));
        const auto after = rig.run (ofxtest::silence (ofxtest::samples (3.0)));
        const double end = ofxtest::peakDb (after.l, (size_t) ofxtest::samples (2.5));
        std::printf ("    %s: %.1f dB 2.5 s after the note\n", engine == kTone ? "tone" : "string", end);
        OFX_CHECK (end < -90.0);
    }
}

OFX_TEST (hold_keeps_it_going)
{
    for (int engine : { kTone, kString })
    {
        Rig<Plugin> rig;
        rig.set (ids::engine, (float) engine);
        rig.run (note (220.0, 2.0));
        rig.set (ids::hold, 1.0f);
        const auto held = rig.run (ofxtest::silence (ofxtest::samples (3.0)));
        const double level = ofxtest::rmsDb (held.l, (size_t) ofxtest::samples (2.0));
        std::printf ("    %s held, 2 s without input: %.1f dB\n", engine == kTone ? "tone" : "string", level);
        OFX_CHECK (level > -40.0);
        rig.set (ids::hold, 0.0f);
        const auto after = rig.run (ofxtest::silence (ofxtest::samples (3.0)));
        OFX_CHECK (ofxtest::peakDb (after.l, (size_t) ofxtest::samples (2.5)) < -90.0);
    }
}

OFX_TEST (auto_moves_up)
{
    Rig<Plugin> rig;
    rig.set (ids::harmonic, (float) kAuto);
    const auto howl = howlOnly (rig, note (196.0, 7.0));
    const size_t a = (size_t) ofxtest::samples (0.8), b = (size_t) ofxtest::samples (6.0);
    const double first = pitchOf (Signal (howl.begin(), howl.begin() + (long) ofxtest::samples (1.6)), a), last = pitchOf (howl, b);
    std::printf ("    auto: %.1f Hz then %.1f Hz\n", first, last);
    OFX_CHECK (std::abs (first - 196.0) < 4.0 && last > 380.0);
}

OFX_TEST (mix_zero_is_the_input_and_loud_input_is_bounded)
{
    Rig<Plugin> dry;
    dry.set (ids::mix, 0.0f);
    const auto in = ofxtest::noise (ofxtest::samples (0.3), 0.5f, 3);
    OFX_CHECK (ofxtest::nearlyEqual (dry.run (in).l, in));
    Rig<Plugin> loud;
    loud.set (ids::engine, (float) kString);
    loud.set (ids::amount, 100.0f);
    loud.set (ids::sensitivity, 100.0f);
    const auto out = loud.run (ofxtest::sine (ofxtest::samples (4.0), 82.4, 12.0));
    OFX_CHECK (ofxtest::isBounded (out.l, 8.0f));
}

OFX_TEST (cpu)
{
    if (ofxtest::skipCpuCheck())
        return;
    const auto in = note (110.0, 4.0);
    double best = 1.0e9;
    for (int k = 0; k < 3; ++k)
    {
        Rig<Plugin> rig;
        rig.set (ids::engine, (float) kString);
        rig.set (ids::range, (float) kBass);
        rig.set (ids::vibDepth, 20.0f);
        const double start = juce::Time::getMillisecondCounterHiRes();
        rig.run (in);
        best = std::min (best, (juce::Time::getMillisecondCounterHiRes() - start) / 40.0);
    }
    std::printf ("    %.2f %% of one core\n", best);
    OFX_CHECK (best <= 12.0); // a guard against runaway cost
}

OFX_TEST (fuzz) { ofxtest::checkFuzz<Plugin>(); }
OFX_TEST (state_round_trip) { ofxtest::checkStateRoundTrip<Plugin>(); }
OFX_TEST (mono_switch) { ofxtest::checkMonoSwitch<Plugin>(); }
OFX_TEST (bypass) { ofxtest::checkBypass<Plugin>(); }
OFX_TEST (latency) { ofxtest::checkLatencyMatchesImpulse<Plugin> ([] (Rig<Plugin>& r) { r.set (ids::mix, 0.0f); }); }
OFX_TEST (translations) { ofxtest::checkTranslations<Plugin>(); }
OFX_TEST (parameter_text) { ofxtest::checkParameterText<Plugin>(); }
OFX_TEST (presets_process) { ofxtest::checkPresetsProcess<Plugin>(); }
OFX_TEST (editor_renders) { ofxtest::checkEditorRenders<Plugin>(); }
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<Plugin>(); }
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<Plugin>(); }

OFX_TEST (pictures_at_two_sizes)
{
    const auto dir = juce::SystemStats::getEnvironmentVariable ("OFX_SNAPSHOT_DIR", {});
    if (dir.isEmpty())
        return;
    Rig<Plugin> rig;
    // something to show: two plucked notes
    rig.run (ofxtest::sine (ofxtest::samples (3.0), 196.0, -10.0));
    auto& words = ofx::core::Translations::get();
    for (bool italian : { false, true })
    {
        words.setLanguage (italian ? ofx::Language::Italian : ofx::Language::English, false);
        const auto full = ofxtest::renderEditor (rig);
        for (int percent : { 100, 75 })
        {
            const auto image = percent == 100 ? full : ofxtest::renderEditor (rig, full.getWidth() * 3 / 4, full.getHeight() * 3 / 4);
            const auto file = juce::File (dir).getChildFile (rig.proc.getName() + (italian ? "_it_" : "_en_") + juce::String (percent) + ".png");
            file.getParentDirectory().createDirectory();
            file.deleteFile();
            juce::FileOutputStream stream (file);
            if (stream.openedOk())
                juce::PNGImageFormat().writeImageToStream (image, stream);
        }
    }
    words.setLanguage (ofx::Language::English, false);
}

OFX_TEST (hold_button_is_momentary_and_can_latch)
{
    Rig<Plugin> rig;
    std::unique_ptr<juce::AudioProcessorEditor> editor (rig.proc.createEditor());
    std::vector<HoldButton*> found;
    findAll (*editor, found);
    OFX_CHECK (found.size() == 1);
    if (found.size() != 1)
        return;
    auto& button = *found[0];
    auto held = [&] { return rig.proc.getState().getRawParameterValue (ids::hold)->load() > 0.5f; };
    const juce::Point<float> big (20.0f, 10.0f), small (button.latchArea().getCentre().toFloat());
    button.mouseDown (mouse (button, big, big));
    OFX_CHECK (held());
    button.mouseUp (mouse (button, big, big));
    OFX_CHECK (! held());
    click (button, small);
    OFX_CHECK (button.isLatching() && ! held());
    click (button, big);
    OFX_CHECK (held());
    click (button, big);
    OFX_CHECK (! held());
    click (button, big);
    click (button, small); // leaving the latch lets go
    OFX_CHECK (! button.isLatching() && ! held());
    // closing the editor while the button is down lets go too
    button.mouseDown (mouse (button, big, big));
    editor.reset();
    OFX_CHECK (! held());
}

OFX_TEST (history_is_a_growing_curve)
{
    Rig<Plugin> rig;
    rig.run (note (196.0, 3.0));
    double previous = 0.0;
    int rising = 0;
    for (int age = 89; age >= 0; --age)
    {
        const double v = rig.proc.history (age);
        OFX_CHECK (v >= previous - 0.01);
        rising += v > previous + 0.001 ? 1 : 0;
        previous = v;
    }
    std::printf ("    howl after 3 s %.2f, rising in %d of 90 steps\n", previous, rising);
    OFX_CHECK (previous > 0.95 && rising > 20);
}
