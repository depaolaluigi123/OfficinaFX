// Tests of Officina Rotary Speaker (see SPEC.md). Run by CTest at 44.1 and 96 kHz.
#include <ofx/dsp/Crossover.h>
#include <ofx/dsp/FractionalDelay.h>
#include <ofx/test/ProcessorTests.h>

#include <RotarySpeakerEditor.h>

#include <RotarySpeakerIds.h>
#include <RotarySpeakerProcessor.h>

using namespace ofx::rotary;
using ofxtest::Rig;
using ofxtest::Signal;

namespace
{
using Plugin = RotaryProcessor;

/** The Rotary pedal of the chain at its default knobs, written out (slow, drive 0.2, balance 0.5, distance 0.3, mix 1). */
std::pair<Signal, Signal> pedal (const Signal& in)
{
    const double fs = ofxtest::sampleRate();
    ofx::dsp::Crossover split;
    split.prepare (fs, 2);
    split.setFrequency (0, 800.0);
    ofx::dsp::FractionalDelay horn, drum;
    horn.prepare ((int) (0.004 * fs) + 8);
    drum.prepare ((int) (0.004 * fs) + 8);
    double phase[2] = {};
    const double rate[2] = { 0.8, 0.7 };
    std::pair<Signal, Signal> out { Signal (in.size()), Signal (in.size()) };
    const double g = 1.0 + 8.0 * 0.2, near = 1.0 - 0.6 * 0.3;
    for (size_t i = 0; i < in.size(); ++i)
    {
        double band[ofx::dsp::Crossover::kMaxBands];
        split.process (std::tanh ((double) in[i] * g) / std::pow (g, 0.7), band);
        for (int k = 0; k < 2; ++k)
        {
            phase[k] += rate[k] / fs;
            phase[k] -= std::floor (phase[k]);
        }
        horn.write (band[1]);
        drum.write (band[0]);
        double o[2];
        for (int c = 0; c < 2; ++c)
        {
            const double a = 2.0 * ofxtest::kTestPi * (phase[0] + 0.25 * c), b = 2.0 * ofxtest::kTestPi * (-phase[1] + 0.25 * c);
            const double h = horn.read ((0.0008 + 0.00045 * near * std::sin (a)) * fs) * (1.0 - 0.6 * near * (0.5 - 0.5 * std::cos (a)));
            const double d = drum.read ((0.0008 + 0.00012 * near * std::sin (b)) * fs) * (1.0 - 0.45 * near * (0.5 - 0.5 * std::cos (b)));
            o[c] = 1.35 * (h + d);
        }
        horn.advance();
        drum.advance();
        out.first[i] = (float) o[0];
        out.second[i] = (float) o[1];
    }
    return out;
}

Signal shifted (const Signal& s, size_t by)
{
    return Signal (s.begin() + (long) by, s.end());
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
    const int n = ofxtest::samples (3.0);
    auto in = ofxtest::sine (n, 220.0, -20.0);
    const auto hi = ofxtest::sine (n, 1900.0, -26.0);
    for (size_t i = 0; i < in.size(); ++i)
        in[i] += hi[i];
    Rig<Plugin> rig;
    const size_t lat = (size_t) rig.proc.getLatencySamples();
    auto padded = in;
    padded.resize (in.size() + lat, 0.0f);
    const auto out = rig.run (padded);
    const auto ref = pedal (in);
    const size_t skip = (size_t) ofxtest::samples (0.1);
    Signal a = shifted (out.l, lat + skip), b = shifted (ref.first, skip), c = shifted (out.r, lat + skip), d = shifted (ref.second, skip);
    a.resize (b.size());
    c.resize (d.size());
    const double l = ofxtest::nullDb (a, b), r = ofxtest::nullDb (c, d);
    std::printf ("    null against the pedal: L %.1f dB, R %.1f dB (latency %d)\n", l, r, (int) lat);
    OFX_CHECK (l < -40.0 && r < -40.0);
}

OFX_TEST (speed_order_is_brake_slow_fast)
{
    Rig<Plugin> rig;
    auto* speed = dynamic_cast<juce::AudioParameterChoice*> (rig.proc.getState().getParameter (ids::speed));
    OFX_CHECK (speed != nullptr && speed->choices == juce::StringArray ({ "Brake", "Slow", "Fast" }));
    OFX_CHECK (speed->getIndex() == kSlow && kBrake == 0 && kSlow == 1 && kFast == 2);
}

OFX_TEST (speeds_and_inertia)
{
    Rig<Plugin> rig;
    const auto block = ofxtest::sine (ofxtest::samples (0.1), 300.0, -20.0);
    rig.run (block);
    OFX_CHECK_NEAR (rig.proc.getRotorHz (0), 0.8, 0.01);
    OFX_CHECK_NEAR (rig.proc.getRotorHz (1), 0.7, 0.01);
    rig.set (ids::speed, (float) kFast);
    rig.run (ofxtest::sine (ofxtest::samples (0.3), 300.0, -20.0));
    const double horn = rig.proc.getRotorHz (0), drum = rig.proc.getRotorHz (1);
    OFX_CHECK_NEAR (horn, 6.7 - (6.7 - 0.8) * std::exp (-1.0), 0.05); // one time constant of the horn
    OFX_CHECK_NEAR (drum, 5.7 - (5.7 - 0.7) * std::exp (-0.3 / 1.3), 0.05);
    rig.set (ids::speed, (float) kBrake);
    for (int i = 0; i < 160; ++i)
        rig.run (block);
    std::printf ("    horn after 0.3 s of spin up %.2f Hz, drum %.2f Hz; braked %.3f / %.3f Hz\n", horn, drum, rig.proc.getRotorHz (0),
                 rig.proc.getRotorHz (1));
    OFX_CHECK (rig.proc.getRotorHz (0) < 0.001f && rig.proc.getRotorHz (1) < 0.01f);
}

OFX_TEST (midi_switches_the_speed_until_the_parameter_moves)
{
    Rig<Plugin> rig;
    const auto block = ofxtest::sine (ofxtest::samples (0.02), 300.0, -20.0); // one host block, also at 96 kHz
    auto send = [&] (int cc, int value)
    {
        rig.midi.clear();
        rig.midi.addEvent (juce::MidiMessage::controllerEvent (1, cc, value), 0);
        rig.run (block, (int) block.size());
        rig.midi.clear();
    };
    rig.run (block);
    send (1, 127);
    OFX_CHECK (rig.proc.getActiveSpeed() == kSlow); // off by default
    rig.set (ids::midi, (float) kModWheel);
    send (1, 127);
    OFX_CHECK (rig.proc.getActiveSpeed() == kFast);
    send (1, 0);
    OFX_CHECK (rig.proc.getActiveSpeed() == kSlow);
    rig.set (ids::midi, (float) kSustain);
    send (64, 127);
    OFX_CHECK (rig.proc.getActiveSpeed() == kFast);
    send (64, 0);
    OFX_CHECK (rig.proc.getActiveSpeed() == kFast);
    send (64, 127);
    OFX_CHECK (rig.proc.getActiveSpeed() == kSlow);
    rig.set (ids::speed, (float) kBrake);
    rig.run (block);
    OFX_CHECK (rig.proc.getActiveSpeed() == kBrake);
}

OFX_TEST (drive_is_oversampled)
{
    // a 5 kHz tone driven hard: the 5th harmonic must not fold back (brake, so nothing is modulated)
    Rig<Plugin> rig;
    rig.set (ids::drive, 100.0f);
    rig.set (ids::speed, (float) kBrake);
    const double fs = ofxtest::sampleRate(), f = 5000.0;
    const auto out = rig.run (ofxtest::sine (ofxtest::samples (1.0), f, -6.0));
    auto mag = [&] (double hz)
    {
        double re = 0.0, im = 0.0, norm = 0.0;
        const size_t from = out.l.size() / 2;
        for (size_t i = from; i < out.l.size(); ++i)
        {
            const double w = 0.5 - 0.5 * std::cos (2.0 * ofxtest::kTestPi * (double) (i - from) / (double) (out.l.size() - from));
            re += w * out.l[i] * std::cos (2.0 * ofxtest::kTestPi * hz * (double) i / fs);
            im += w * out.l[i] * std::sin (2.0 * ofxtest::kTestPi * hz * (double) i / fs);
            norm += w;
        }
        return 2.0 * std::sqrt (re * re + im * im) / norm;
    };
    if (fs < 48000.0)
    {
        const double alias = ofxtest::toDb (mag (fs - 5.0 * f) / mag (f));
        std::printf ("    fold-back of the 5th harmonic %.1f dB\n", alias);
        OFX_CHECK (alias < -50.0);
    }
}

OFX_TEST (mix_zero_is_the_delayed_input)
{
    Rig<Plugin> rig;
    rig.set (ids::mix, 0.0f);
    const auto in = ofxtest::noise (ofxtest::samples (0.5), 0.5f, 3);
    const auto out = rig.run (in);
    const size_t lat = (size_t) rig.proc.getLatencySamples();
    double worst = 0.0;
    for (size_t i = lat; i < in.size(); ++i)
        worst = std::max (worst, (double) std::abs (out.l[i] - in[i - lat]));
    OFX_CHECK (worst < 1.0e-6);
}

OFX_TEST (width_and_angle_zero_are_mono)
{
    for (int which = 0; which < 2; ++which)
    {
        Rig<Plugin> rig;
        rig.set (which == 0 ? ids::width : ids::angle, 0.0f);
        const auto out = rig.run (ofxtest::noise (ofxtest::samples (0.5), 0.4f, 12));
        OFX_CHECK (ofxtest::nearlyEqual (out.l, out.r));
    }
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
        rig.set (ids::cabinet, 50.0f);
        rig.set (ids::drive, 60.0f);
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

OFX_TEST (mouse_clicks_the_speed_buttons)
{
    Rig<Plugin> rig;
    std::unique_ptr<juce::AudioProcessorEditor> editor (rig.proc.createEditor());
    std::vector<ofx::uikit::Segmented*> found;
    findAll (*editor, found);
    OFX_CHECK (found.size() == 1);
    if (found.size() != 1)
        return;
    for (int k : { 1, 2, 0 })
    {
        click (*found[0], { found[0]->getWidth() * ((float) k + 0.5f) / 3.0f, found[0]->getHeight() * 0.5f });
        OFX_CHECK ((int) rig.proc.getState().getRawParameterValue (ids::speed)->load() == k);
    }
}

OFX_TEST (the_drawing_points_at_the_microphone_of_the_louder_channel)
{
    const double pi = ofxtest::kTestPi;
    for (double micDegrees : { 90.0, 150.0 })
    {
        // left is left: seen from above with the listener at the bottom, x = sin (direction) is negative
        OFX_CHECK (std::sin (RotorView::micDirection (0, micDegrees)) < 0.0 && std::sin (RotorView::micDirection (1, micDegrees)) > 0.0);
        for (int rotor = 0; rotor < 2; ++rotor)
        {
            Rig<Plugin> rig;
            rig.set (ids::balance, rotor == 0 ? 100.0f : 0.0f);
            rig.set (ids::angle, (float) micDegrees);
            rig.set (ids::drive, 0.0f);
            rig.set (ids::distance, 0.0f);
            const int block = ofxtest::samples (0.01);
            const auto tone = ofxtest::sine (block, rotor == 0 ? 4000.0 : 200.0, -20.0); // whole periods per block
            double best[2] = {}, direction[2] = {};
            for (int i = 0; i < 400; ++i)
            {
                const auto out = rig.run (tone, block);
                if (i < 50)
                    continue;
                const double level[2] = { ofxtest::rmsDb (out.l) + 200.0, ofxtest::rmsDb (out.r) + 200.0 };
                for (int c = 0; c < 2; ++c)
                    if (level[c] > best[c])
                    {
                        best[c] = level[c];
                        direction[c] = RotorView::rotorDirection (rotor, rig.proc.getRotorPhase (rotor), micDegrees);
                    }
            }
            for (int c = 0; c < 2; ++c)
            {
                const double off = std::remainder (direction[c] - RotorView::micDirection (c, micDegrees), 2.0 * pi) * 180.0 / pi;
                std::printf ("    mics %.0f deg, %s, %s loudest with the mouth %.0f deg from its microphone\n", micDegrees,
                             rotor == 0 ? "horn" : "drum", c == 0 ? "left" : "right", off);
                OFX_CHECK (std::abs (off) < 20.0);
            }
        }
    }
}
