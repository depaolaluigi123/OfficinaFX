// Tests of Officina Swell (see SPEC.md). Run by CTest at 44.1 and 96 kHz.
#include <ofx/test/ProcessorTests.h>

#include <SwellEditor.h>

#include <SwellIds.h>
#include <SwellProcessor.h>

using namespace ofx::swell;
using ofxtest::Rig;
using ofxtest::Signal;

namespace
{
using Plugin = SwellProcessor;

/** The Swell pedal of the chain at its default knobs, written out. */
Signal pedal (const Signal& in)
{
    const double fs = ofxtest::sampleRate();
    auto k = [fs] (double s) { return 1.0 - std::exp (-1.0 / (s * fs)); };
    double fast = 0.0, slow = 0.0, ramp = 0.0, gain = 0.0;
    const double rise = 1.0 / (404.0 * 0.001 * fs), floorLevel = std::pow (10.0, -50.0 / 20.0), ratio = 2.9;
    int guard = 0;
    bool primed = true;
    Signal out (in.size());
    for (size_t i = 0; i < in.size(); ++i)
    {
        const double x = std::abs ((double) in[i]);
        fast += (x > fast ? k (0.001) : k (0.020)) * (x - fast);
        slow += k (0.060) * (x - slow);
        if (guard > 0)
            --guard;
        if (fast < floorLevel)
        {
            primed = true;
            ramp = std::max (0.0, ramp - 1.0 / (0.05 * fs));
        }
        else
        {
            if (guard == 0 && (primed || fast > ratio * slow))
            {
                ramp = 0.0;
                guard = (int) (0.12 * fs);
                primed = false;
            }
            ramp = std::min (1.0, ramp + rise);
        }
        gain += k (0.004) * (ramp - gain);
        out[i] = (float) (in[i] * gain);
    }
    return out;
}

/** Plucks (a burst of noise at the start, then a decaying tone) at the given times. */
Signal plucks (double seconds, const std::vector<double>& at)
{
    Signal s ((size_t) ofxtest::samples (seconds), 0.0f);
    const auto n = ofxtest::noise (ofxtest::samples (0.01), 0.5f, 5);
    for (double t : at)
    {
        const size_t from = (size_t) ofxtest::samples (t);
        for (size_t i = from; i < s.size(); ++i)
        {
            const double u = (double) (i - from) / ofxtest::sampleRate();
            if (u > 0.45)
                break;
            s[i] += (float) (0.4 * std::exp (-u * 5.0) * std::sin (2.0 * ofxtest::kTestPi * 220.0 * u));
            if (i - from < n.size())
                s[i] += n[i - from];
        }
    }
    return s;
}

double peakAfter (const Signal& s, double t, double length)
{
    return ofxtest::peakLinear (s, (size_t) ofxtest::samples (t), (size_t) ofxtest::samples (t + length));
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
    const auto in = plucks (2.5, { 0.1, 0.8, 1.6 });
    Rig<Plugin> rig;
    const double null = ofxtest::nullDb (rig.run (in).l, pedal (in));
    std::printf ("    null against the pedal %.1f dB\n", null);
    OFX_CHECK (null < -60.0);
}

OFX_TEST (look_ahead_removes_the_pick)
{
    // a second pick while the first note still rings and the gain is open
    const auto in = plucks (2.0, { 0.1, 0.45 });
    double pick[2];
    for (int k = 0; k < 2; ++k)
    {
        const double ahead = k == 0 ? 0.0 : 0.008;
        Rig<Plugin> rig;
        rig.set (ids::lookAhead, (float) (ahead * 1000.0));
        const auto out = rig.run (in);
        pick[k] = peakAfter (out.l, 0.45 + ahead, 0.012);
        OFX_CHECK (rig.proc.getLatencySamples() == (int) std::lround (ahead * ofxtest::sampleRate()));
    }
    std::printf ("    peak of the pick: %.1f dB without look ahead, %.1f dB with 8 ms\n", ofxtest::toDb (pick[0]), ofxtest::toDb (pick[1]));
    OFX_CHECK (pick[1] < 0.25 * pick[0]);
}

OFX_TEST (attack_time_and_curves)
{
    const auto in = ofxtest::sine (ofxtest::samples (2.0), 500.0, -12.0);
    const double full = std::pow (10.0, -12.0 / 20.0);
    for (int curve = 0; curve < 3; ++curve)
    {
        Rig<Plugin> rig;
        rig.set (ids::curve, (float) curve);
        rig.set (ids::attack, 1000.0f);
        const auto out = rig.run (in);
        const double half = peakAfter (out.l, 0.49, 0.02) / full, end = peakAfter (out.l, 1.2, 0.1) / full;
        std::printf ("    curve %d: gain %.3f at half of the attack, %.3f after it\n", curve, half, end);
        const double expected = shape (curve, 0.5);
        OFX_CHECK (std::abs (half - expected) < 0.03 && std::abs (end - 1.0) < 0.01);
    }
}

OFX_TEST (retrigger_modes)
{
    // a second, louder note while the first still sounds
    auto in = ofxtest::sine (ofxtest::samples (1.6), 300.0, -30.0);
    for (size_t i = (size_t) ofxtest::samples (1.0); i < in.size(); ++i)
        in[i] *= 8.0f;
    double g[2];
    for (int mode = 0; mode < 2; ++mode)
    {
        Rig<Plugin> rig;
        rig.set (ids::retrigger, (float) mode);
        g[mode] = peakAfter (rig.run (in).l, 1.05, 0.02) / (8.0 * std::pow (10.0, -30.0 / 20.0));
    }
    std::printf ("    gain 50 ms after the new note: every note %.2f, after silence %.2f\n", g[0], g[1]);
    OFX_CHECK (g[0] < 0.3 && g[1] > 0.95);
}

OFX_TEST (sidechain_triggers)
{
    Rig<Plugin> rig (true);
    rig.set (ids::source, 1.0f);
    const auto in = ofxtest::sine (ofxtest::samples (1.0), 300.0, -12.0);
    const auto quiet = ofxtest::silence ((int) in.size());
    const auto out = rig.run (in, in, &quiet, &quiet);
    OFX_CHECK (ofxtest::peakLinear (out.l) < 1.0e-3);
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
        rig.set (ids::filter, 80.0f);
        rig.set (ids::lookAhead, 5.0f);
        const double start = juce::Time::getMillisecondCounterHiRes();
        rig.run (in);
        best = std::min (best, (juce::Time::getMillisecondCounterHiRes() - start) / 40.0);
    }
    std::printf ("    %.2f %% of one core\n", best);
}

OFX_TEST (fuzz) { ofxtest::checkFuzz<Plugin>(); }
OFX_TEST (state_round_trip) { ofxtest::checkStateRoundTrip<Plugin>(); }
OFX_TEST (mono_switch) { ofxtest::checkMonoSwitch<Plugin> ("mono", [] (Rig<Plugin>& r) { r.set (ids::depth, 0.0f); }); }
OFX_TEST (bypass) { ofxtest::checkBypass<Plugin> ([] (Rig<Plugin>& r) { r.set (ids::lookAhead, 5.0f); }); }
OFX_TEST (latency)
{
    ofxtest::checkLatencyMatchesImpulse<Plugin> ([] (Rig<Plugin>& r)
                                                 {
                                                     r.set (ids::lookAhead, 7.0f);
                                                     r.set (ids::mix, 0.0f);
                                                 });
}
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
