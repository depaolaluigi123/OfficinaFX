// Tests of Officina Slicer (see SPEC.md). Run by CTest at 44.1 and 96 kHz.
#include <ofx/test/ProcessorTests.h>

#include <SlicerEditor.h>

#include <SlicerPatterns.h>
#include <SlicerProcessor.h>

using namespace ofx::slicer;
using ofxtest::Rig;
using ofxtest::Signal;

namespace
{
using Plugin = SlicerProcessor;

/** The Slicer pedal of the chain at its default knobs with the given pattern bits; host stopped, 120 BPM. */
Signal pedal (const Signal& in, unsigned bits)
{
    const double fs = ofxtest::sampleRate();
    double beats = 0.0, gate = 1.0;
    const double smooth = 1.0 - std::exp (-1.0 / (0.008 * fs)), length = 0.05 + 0.95 * 0.6;
    Signal out (in.size());
    for (size_t i = 0; i < in.size(); ++i)
    {
        const double p = beats / 0.25 + 1.0e-9;
        beats += 2.0 / fs;
        const double whole = std::floor (p);
        const bool open = ((bits >> ((int) whole % 16)) & 1u) != 0 && p - whole < length;
        gate += smooth * ((open ? 1.0 : 0.0) - gate);
        out[i] = (float) (in[i] * gate);
    }
    return out;
}

/** Peak of the output around the middle of the open part of 1/16 step `s` at 120 BPM. */
double atStep (const Signal& out, int s)
{
    const size_t from = (size_t) ofxtest::samples (0.125 * s + 0.04);
    return ofxtest::peakLinear (out, from, from + (size_t) ofxtest::samples (0.02));
}

Signal tone (double seconds) { return ofxtest::sine (ofxtest::samples (seconds), 1000.0, -6.0); }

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

OFX_TEST (matches_the_pedal_on_its_eight_patterns)
{
    static constexpr unsigned bits[8] = { 0xffffu, 0x5555u, 0x7777u, 0x1111u, 0xddddu, 0x9249u, 0xb6dbu, 0xf0f5u };
    const auto in = ofxtest::noise (ofxtest::samples (2.5), 0.3f, 3);
    double worst = -300.0;
    for (int k = 0; k < 8; ++k)
    {
        for (int s = 0; s < 16; ++s)
            OFX_CHECK ((patternStep (k, s).level > 0.5f) == (((bits[k] >> s) & 1u) != 0));
        Rig<Plugin> rig;
        rig.set (ids::pattern, (float) k);
        const auto out = rig.run (in);
        // the pedal starts open, as the plugin does
        worst = std::max (worst, ofxtest::nullDb (out.l, pedal (in, bits[k])));
    }
    std::printf ("    worst null against the pedal %.1f dB\n", worst);
    OFX_CHECK (worst < -60.0);
}

OFX_TEST (every_ready_pattern_has_sixteen_steps)
{
    for (int k = 0; k < kPatterns; ++k)
    {
        int count = 0;
        for (const char* c = kPatternText[k]; *c != 0; ++c)
            count += *c != '-' ? 1 : 0;
        OFX_CHECK (count == 16);
    }
}

OFX_TEST (custom_steps_level_tie_probability_and_length)
{
    Rig<Plugin> rig;
    rig.set (ids::pattern, (float) kCustom);
    rig.set (ids::length, 4.0f);
    rig.set (ids::step (ids::level, 1).toRawUTF8(), 50.0f);
    rig.set (ids::step (ids::level, 2).toRawUTF8(), 0.0f);
    rig.set (ids::step (ids::chance, 3).toRawUTF8(), 0.0f);
    rig.set (ids::step (ids::tie, 0).toRawUTF8(), 1.0f);
    const auto out = rig.run (tone (1.2));
    const double full = std::pow (10.0, -6.0 / 20.0);
    OFX_CHECK_NEAR (atStep (out.l, 4) / full, 1.0, 0.02);
    OFX_CHECK_NEAR (atStep (out.l, 5) / full, 0.5, 0.02);
    OFX_CHECK (atStep (out.l, 6) / full < 0.01 && atStep (out.l, 7) / full < 0.01);
    // tied: still open just before the next step
    const double late = ofxtest::peakLinear (out.l, (size_t) ofxtest::samples (0.61), (size_t) ofxtest::samples (0.622));
    OFX_CHECK (late / full > 0.95);
}

OFX_TEST (probability_is_repeatable_and_about_right)
{
    int played = 0;
    for (int i = 0; i < 4000; ++i)
        played += Engine::chanceOf (i) < 0.3 ? 1 : 0;
    std::printf ("    probability 30 %%: %.1f %% of the steps play\n", played / 40.0);
    OFX_CHECK (played > 1100 && played < 1300);
}

OFX_TEST (swing_delays_the_second_step)
{
    Rig<Plugin> rig;
    rig.set (ids::swing, 60.0f);
    rig.set (ids::gate, 30.0f);
    rig.set (ids::attack, 0.5f);
    rig.set (ids::release, 0.5f);
    const auto out = rig.run (tone (0.6));
    // step 1 starts at 0.125 s * 1.3
    OFX_CHECK (ofxtest::peakLinear (out.l, (size_t) ofxtest::samples (0.13), (size_t) ofxtest::samples (0.155)) < 0.05);
    OFX_CHECK (ofxtest::peakLinear (out.l, (size_t) ofxtest::samples (0.167), (size_t) ofxtest::samples (0.18)) > 0.4);
}

OFX_TEST (pan_and_filter_lanes)
{
    Rig<Plugin> rig;
    rig.set (ids::gate, 100.0f);
    rig.set (ids::panOn, 1.0f);
    for (int s = 0; s < kSteps; ++s)
        rig.set (ids::step (ids::pan, s).toRawUTF8(), 100.0f);
    auto out = rig.run (tone (0.5));
    OFX_CHECK (ofxtest::rmsDb (out.l, out.l.size() / 2) < -60.0 && ofxtest::rmsDb (out.r, out.r.size() / 2) > -12.0);
    rig.set (ids::panOn, 0.0f);
    rig.set (ids::filterOn, 1.0f);
    for (int s = 0; s < kSteps; ++s)
        rig.set (ids::step (ids::filter, s).toRawUTF8(), 0.0f);
    out = rig.run (tone (0.5));
    OFX_CHECK (ofxtest::rmsDb (out.l, out.l.size() / 2) < -30.0);
}

OFX_TEST (input_restarts_the_pattern)
{
    Rig<Plugin> rig;
    rig.set (ids::pattern, 3.0f); // only every fourth step
    rig.set (ids::retrigger, (float) kByInput);
    auto in = ofxtest::silence (ofxtest::samples (0.8));
    const size_t from = (size_t) ofxtest::samples (0.3);
    const auto note = tone (0.5);
    std::copy (note.begin(), note.end(), in.begin() + (long) from);
    const auto out = rig.run (in);
    OFX_CHECK (ofxtest::peakLinear (out.l, from + (size_t) ofxtest::samples (0.03), from + (size_t) ofxtest::samples (0.06)) > 0.4);
}

OFX_TEST (mix_zero_is_the_input)
{
    Rig<Plugin> rig;
    rig.set (ids::mix, 0.0f);
    const auto in = ofxtest::noise (ofxtest::samples (0.3), 0.5f, 3);
    OFX_CHECK (ofxtest::nearlyEqual (rig.run (in).l, in));
}

OFX_TEST (cpu)
{
    if (ofxtest::skipCpuCheck())
        return;
    const auto in = ofxtest::noise (ofxtest::samples (4.0), 0.3f, 5);
    double best = 1.0e9;
    for (int k = 0; k < 3; ++k)
    {
        Rig<Plugin> rig;
        rig.set (ids::filterOn, 1.0f);
        rig.set (ids::panOn, 1.0f);
        const double start = juce::Time::getMillisecondCounterHiRes();
        rig.run (in);
        best = std::min (best, (juce::Time::getMillisecondCounterHiRes() - start) / 40.0);
    }
    std::printf ("    %.2f %% of one core\n", best);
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
    auto in = ofxtest::sine (ofxtest::samples (2.0), 196.0, -10.0);
    for (size_t i = 0; i < in.size(); ++i)
        in[i] *= (float) std::exp (-2.0 * std::fmod ((double) i / ofxtest::sampleRate(), 1.0));
    rig.run (in);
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

OFX_TEST (mouse_paints_steps_and_clicks_lanes_and_cells)
{
    Rig<Plugin> rig;
    std::unique_ptr<juce::AudioProcessorEditor> editor (rig.proc.createEditor());
    std::vector<ofx::gui::StepSequencerView*> bars;
    std::vector<CellRow*> rows;
    std::vector<juce::TextButton*> buttons;
    findAll (*editor, bars);
    findAll (*editor, rows);
    findAll (*editor, buttons);
    OFX_CHECK (bars.size() == 1 && rows.size() == 2);
    if (bars.size() != 1 || rows.size() != 2)
        return;
    // the four lane buttons are the ones added just before the pattern menu
    std::vector<juce::TextButton*> lanes;
    for (auto* b : buttons)
        if (b->getWidth() == 108)
            lanes.push_back (b);
    OFX_CHECK (lanes.size() == 4);
    if (lanes.size() != 4)
        return;
    auto value = [&] (const juce::String& id) { return rig.proc.getState().getRawParameterValue (id)->load(); };
    auto& view = *bars[0];
    const float w = (float) view.getWidth() - 4.0f, h = (float) view.getHeight() - 4.0f;
    auto at = [&] (int step, float v) { return juce::Point<float> (2.0f + w * ((float) step + 0.5f) / 16.0f, 2.0f + h * (1.0f - v)); };

    // drag across steps 2..5 at half height: a ready pattern turns into Custom
    view.mouseDown (mouse (view, at (2, 0.5f), at (2, 0.5f)));
    view.mouseDrag (mouse (view, at (5, 0.5f), at (2, 0.5f), true));
    view.mouseUp (mouse (view, at (5, 0.5f), at (2, 0.5f), true));
    OFX_CHECK ((int) value (ids::pattern) == kCustom);
    for (int s = 2; s <= 5; ++s)
        OFX_CHECK_NEAR (value (ids::step (ids::level, s)), 50.0, 1.0);
    OFX_CHECK_NEAR (value (ids::step (ids::level, 6)), 100.0, 0.1);

    static const char* lane[3] = { ids::chance, ids::pan, ids::filter };
    static const double expected[3] = { 25.0, -50.0, 25.0 };
    for (int k = 0; k < 3; ++k)
    {
        click (*lanes[(size_t) k + 1], { 20.0f, 10.0f }); // as a Component: the button keeps its handlers protected
        click (view, at (7, 0.25f));
        OFX_CHECK_NEAR (value (ids::step (lane[k], 7)), expected[k], 1.5);
    }

    for (int row = 0; row < 2; ++row)
    {
        auto& cells = *rows[(size_t) row];
        const juce::Point<float> third (2.0f + ((float) cells.getWidth() - 4.0f) * 2.5f / 16.0f, (float) cells.getHeight() * 0.5f);
        const auto id = ids::step (row == 0 ? ids::tie : ids::mark, 2);
        click (cells, third);
        OFX_CHECK (value (id) > 0.5f);
        click (cells, third);
        OFX_CHECK (value (id) < 0.5f);
    }
}

OFX_TEST (free_rate_is_dimmed_while_the_step_length_is_synced)
{
    for (int choice : { 0, 7 })
    {
        Rig<Plugin> rig;
        rig.set (ids::sync, (float) choice);
        std::unique_ptr<juce::AudioProcessorEditor> editor (rig.proc.createEditor());
        std::vector<ofx::gui::OfxKnob*> knobs;
        findAll (*editor, knobs);
        int dimmed = 0;
        for (auto* k : knobs)
            dimmed += k->isEnabled() ? 0 : 1;
        OFX_CHECK (dimmed == (choice == 0 ? 0 : 1));
    }
}
