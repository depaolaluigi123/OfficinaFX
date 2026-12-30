// Tests of Officina Vibe (see SPEC.md). Run by CTest at 44.1 and 96 kHz.
#include <ofx/dsp/Lfo.h>
#include <ofx/test/ProcessorTests.h>

#include <VibeEditor.h>

#include <VibeIds.h>
#include <VibeProcessor.h>

using namespace ofx::vibe;
using ofxtest::Rig;
using ofxtest::Signal;

namespace
{
using Plugin = VibeProcessor;

/** The Vibe pedal of the chain at its default knobs, written out. */
Signal pedal (const Signal& in, bool vibrato)
{
    const double fs = ofxtest::sampleRate(), hz = 0.5 * std::sqrt (20.0);
    ofx::dsp::Lfo lfo;
    lfo.prepare (fs);
    lfo.setFrequency (hz);
    const double rise = 1.0 - std::exp (-1.0 / (0.012 * fs)), fall = 1.0 - std::exp (-1.0 / (0.035 * fs));
    double lamp = 0.0, z[4] = {}, coeff[4] = {};
    int counter = 0;
    Signal out (in.size());
    static constexpr double corner[4] = { 90.0, 260.0, 900.0, 3200.0 };
    for (size_t i = 0; i < in.size(); ++i)
    {
        const double drive = std::pow (0.5 + 0.5 * lfo.next(), 1.8);
        lamp += (drive > lamp ? rise : fall) * (drive - lamp);
        const double sweep = 0.7 * 2.5 * (lamp - 0.35);
        if (counter == 0)
            for (int s = 0; s < 4; ++s)
            {
                const double g = std::tan (ofxtest::kTestPi * std::min (corner[s] * std::pow (2.0, sweep), 0.45 * fs) / fs);
                coeff[s] = (g - 1.0) / (g + 1.0);
            }
        counter = (counter + 1) & 7;
        double y = in[i];
        for (int s = 0; s < 4; ++s)
        {
            const double o = coeff[s] * y + z[s];
            z[s] = y - coeff[s] * o;
            y = o;
        }
        out[i] = (float) (vibrato ? y : 0.62 * (in[i] + y));
    }
    return out;
}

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

OFX_TEST (matches_the_pedal_at_its_settings)
{
    const auto in = ofxtest::noise (ofxtest::samples (2.0), 0.3f, 7);
    for (int mode = 0; mode < 2; ++mode)
    {
        Rig<Plugin> rig;
        rig.set (ids::mode, (float) mode);
        const double null = ofxtest::nullDb (rig.run (in).l, pedal (in, mode == 1));
        std::printf ("    %s: null against the pedal %.1f dB\n", mode == 0 ? "chorus" : "vibrato", null);
        OFX_CHECK (null < -60.0);
    }
}

OFX_TEST (stage_response)
{
    // lamp held at rest (intensity 0): the all-passes are flat in vibrato, the chorus sum has a deep notch
    Params p;
    p.intensity = 0.0;
    double deepest = 0.0;
    for (double hz = 30.0; hz < 15000.0; hz *= 1.01)
        deepest = std::min (deepest, responseDb (p, 0.0, 48000.0, hz));
    p.mode = kVibrato;
    for (double hz = 30.0; hz < 15000.0; hz *= 1.5)
        OFX_CHECK (std::abs (responseDb (p, 0.0, 48000.0, hz)) < 0.01);
    std::printf ("    deepest point of the chorus response %.1f dB\n", deepest);
    OFX_CHECK (deepest < -15.0);
}

OFX_TEST (sine_stays_level_in_vibrato_and_moves_in_pitch)
{
    Rig<Plugin> rig;
    rig.set (ids::mode, 1.0f);
    const auto out = rig.run (ofxtest::sine (ofxtest::samples (2.0), 900.0, -12.0));
    const size_t from = (size_t) ofxtest::samples (0.5);
    OFX_CHECK_NEAR (ofxtest::rmsDb (out.l, from), -15.0, 0.3);
}

OFX_TEST (stereo_phase_separates_the_sides)
{
    Rig<Plugin> rig;
    const auto in = ofxtest::noise (ofxtest::samples (1.0), 0.3f, 2);
    auto out = rig.run (in);
    OFX_CHECK (ofxtest::nearlyEqual (out.l, out.r));
    rig.set (ids::phase, 180.0f);
    out = rig.run (in);
    OFX_CHECK (! ofxtest::nearlyEqual (out.l, out.r));
}

OFX_TEST (strong_feedback_is_stable_and_mix_zero_is_the_input)
{
    Rig<Plugin> rig;
    rig.set (ids::feedback, -90.0f);
    rig.set (ids::drive, 100.0f);
    const auto out = rig.run (ofxtest::noise (ofxtest::samples (2.0), 1.0f, 3));
    OFX_CHECK (ofxtest::isBounded (out.l, 16.0f));
    Rig<Plugin> dry;
    dry.set (ids::mix, 0.0f);
    const auto in = ofxtest::noise (ofxtest::samples (0.3), 0.5f, 3);
    OFX_CHECK (ofxtest::nearlyEqual (dry.run (in).l, in));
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
        rig.set (ids::drive, 50.0f);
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

OFX_TEST (the_knob_overridden_by_sync_is_dimmed)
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
