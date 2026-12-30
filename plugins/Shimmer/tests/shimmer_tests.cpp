// Tests of Officina Shimmer (see SPEC.md). Run by CTest at 44.1 and 96 kHz.
#include <ofx/dsp/Fft.h>
#include <ofx/dsp/FractionalDelay.h>
#include <ofx/test/ProcessorTests.h>

#include <ShimmerEditor.h>

#include <ShimmerIds.h>
#include <ShimmerProcessor.h>

using namespace ofx::shimmer;
using ofxtest::Rig;
using ofxtest::Signal;

namespace
{
using Plugin = ShimmerProcessor;

/** Share of the power within 3 Hz of the given lines (Hann, one long window from `from`). */
double onLines (const Signal& s, size_t from, const std::vector<double>& lines)
{
    const int order = 17, size = 1 << order;
    ofx::dsp::Fft fft (order);
    std::vector<ofx::dsp::Cpx> buf ((size_t) size);
    for (int i = 0; i < size && from + (size_t) i < s.size(); ++i)
    {
        const double w = 0.5 - 0.5 * std::cos (2.0 * ofxtest::kTestPi * i / size);
        buf[(size_t) i] = { w * (double) s[from + (size_t) i], 0.0 };
    }
    fft.forward (buf.data());
    const double binHz = ofxtest::sampleRate() / size;
    double total = 0.0, on = 0.0;
    for (int k = 1; k < size / 2; ++k)
    {
        const double p = buf[(size_t) k].re * buf[(size_t) k].re + buf[(size_t) k].im * buf[(size_t) k].im;
        total += p;
        for (double f : lines)
            if (std::abs (k * binHz - f) < 3.0)
            {
                on += p;
                break;
            }
    }
    return on / total;
}

/** The two-head delay line shifter of the pedal (60 ms window). */
Signal pedalShifter (const Signal& in, double ratio)
{
    const double window = 0.06 * ofxtest::sampleRate();
    ofx::dsp::FractionalDelay line;
    line.prepare ((int) (2.0 * window) + 80);
    double phase = 0.0;
    Signal out (in.size());
    for (size_t i = 0; i < in.size(); ++i)
    {
        line.write (in[i]);
        const double p2 = phase < 0.5 ? phase + 0.5 : phase - 0.5;
        const double s = std::sin (ofxtest::kTestPi * phase), w = s * s;
        out[i] = (float) (w * line.read (1.0 + phase * window) + (1.0 - w) * line.read (1.0 + p2 * window));
        line.advance();
        phase += (1.0 - ratio) / window;
        phase -= std::floor (phase);
    }
    return out;
}

/** Mean power (dB) of three windows given in dB. */
double blockDb (const double* three)
{
    double sum = 0.0;
    for (int i = 0; i < 3; ++i)
        sum += std::pow (10.0, 0.1 * three[i]);
    return 10.0 * std::log10 (sum / 3.0 + 1.0e-30);
}

Signal burst (double seconds, double burstSeconds = 0.3)
{
    auto in = ofxtest::silence (ofxtest::samples (seconds));
    for (int i = 0; i < ofxtest::samples (burstSeconds); ++i)
    {
        const double t = i / ofxtest::sampleRate();
        in[(size_t) i] = (float) (0.3 * (std::sin (2.0 * ofxtest::kTestPi * 220.0 * t) + std::sin (2.0 * ofxtest::kTestPi * 330.0 * t)));
    }
    return in;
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

OFX_TEST (shifter_is_smoother_than_the_pedals)
{
    const std::vector<double> notes { 220.0, 277.18, 329.63 };
    Signal in ((size_t) ofxtest::samples (5.0), 0.0f);
    for (double f : notes)
        for (size_t i = 0; i < in.size(); ++i)
            in[i] += (float) (0.2 * std::sin (2.0 * ofxtest::kTestPi * f * (double) i / ofxtest::sampleRate()));
    std::vector<double> up { 440.0, 554.36, 659.26 };
    auto shifted = [&] (ofx::dsp::PitchShifter::Mode mode, int order)
    {
        ofx::dsp::PitchShifter s;
        s.prepare (ofxtest::sampleRate(), mode, order);
        s.setSemitones (12.0);
        Signal out (in.size());
        for (size_t i = 0; i < in.size(); ++i)
            out[i] = s.process (in[i]);
        return out;
    };
    using M = ofx::dsp::PitchShifter::Mode;
    const size_t from = (size_t) ofxtest::samples (1.0);
    const int order = ofxtest::sampleRate() > 50000.0 ? 13 : 12;
    const double ours = onLines (shifted (M::PhaseVocoder, order), from, up);
    const double shortFrame = onLines (shifted (M::PhaseVocoder, order - 1), from, up);
    const double aligned = onLines (shifted (M::Granular, order), from, up);
    const double pedal = onLines (pedalShifter (in, 2.0), from, up);
    std::printf ("    octave up of a chord, share within 3 Hz of the right lines: ours %.3f (half frame %.3f, aligned grains %.3f), "
                 "pedal's delay shifter %.3f\n", ours, shortFrame, aligned, pedal);
    OFX_CHECK (ours > pedal + 0.5 && ours >= shortFrame && ours > aligned && ours > 0.9);
}

OFX_TEST (the_tail_climbs_an_octave)
{
    Rig<Plugin> rig;
    rig.set (ids::mix, 100.0f);
    rig.set (ids::amount, 100.0f);
    rig.set (ids::decay, 4.0f);
    rig.set (ids::modDepth, 0.0f);
    const auto in = burst (4.0, 1.0);
    const auto with = rig.run (in);
    Rig<Plugin> dry;
    dry.set (ids::mix, 100.0f);
    dry.set (ids::amount, 0.0f);
    dry.set (ids::decay, 4.0f);
    dry.set (ids::modDepth, 0.0f);
    const auto without = dry.run (in);
    const std::vector<double> up { 440.0, 660.0, 880.0, 1320.0, 1760.0 };
    const size_t from = (size_t) ofxtest::samples (2.0);
    const double a = onLines (with.l, from, up), b = onLines (without.l, from, up);
    std::printf ("    share of the tail an octave or more up: %.3f with shimmer, %.4f without\n", a, b);
    OFX_CHECK (a > 0.05 && b < 0.02);
}

OFX_TEST (decay_time_follows_the_control)
{
    for (float decay : { 1.0f, 6.0f, 30.0f })
    {
        Rig<Plugin> rig;
        rig.set (ids::mix, 100.0f);
        rig.set (ids::amount, 0.0f);
        rig.set (ids::decay, decay);
        rig.set (ids::dampHigh, 0.0f);
        const auto out = rig.run (burst (0.4 * decay + 2.0));
        const double a = ofxtest::rmsDb (out.l, (size_t) ofxtest::samples (0.5), (size_t) ofxtest::samples (0.8));
        const size_t later = (size_t) ofxtest::samples (0.5 + 0.3 * decay);
        const double b = ofxtest::rmsDb (out.l, later, later + (size_t) ofxtest::samples (0.3));
        const double measured = 60.0 * 0.3 * decay / std::max (1.0e-3, a - b);
        std::printf ("    decay %.0f s: measured %.1f s\n", decay, measured);
        OFX_CHECK (measured > 0.7 * decay && measured < 1.5 * decay);
    }
}

OFX_TEST (bounded_at_the_loudest_settings)
{
    // 20 s of a full scale tone into a 60 s tail with the loop wide open, against the same tail without the shimmer
    auto loud = [] (float amount)
    {
        Rig<Plugin> rig;
        rig.set (ids::decay, 60.0f);
        rig.set (ids::amount, amount);
        rig.set (ids::levelB, 100.0f);
        rig.set (ids::pitchB, 0.0f);
        rig.set (ids::pitchA, 0.0f);
        rig.set (ids::dampHigh, 0.0f);
        rig.set (ids::mix, 100.0f);
        const auto in = ofxtest::sine (ofxtest::samples (1.0), 440.0, 0.0);
        double peak = 0.0;
        for (int i = 0; i < 20; ++i)
            peak = std::max (peak, ofxtest::peakLinear (rig.run (in).l));
        double after = 0.0;
        const auto quiet = ofxtest::silence (ofxtest::samples (5.0));
        const double first = ofxtest::rmsDb (rig.run (quiet).l);
        for (int i = 0; i < 3; ++i)
            after = ofxtest::rmsDb (rig.run (quiet).l);
        std::printf ("    amount %3.0f %%: peak %.2f, tail %.1f dB, 15 s later %.1f dB\n", amount, peak, first, after);
        OFX_CHECK (after < first + 2.0); // never grows; with unison voices it may hold itself
        return peak;
    };
    const double without = loud (0.0f), with = loud (100.0f);
    OFX_CHECK (with < std::max (4.0, 1.5 * without));
}

OFX_TEST (freeze_holds_and_ignores_the_input)
{
    Rig<Plugin> rig;
    rig.set (ids::mix, 100.0f);
    rig.run (burst (0.5));
    rig.set (ids::freeze, 1.0f);
    const auto a = rig.run (ofxtest::silence (ofxtest::samples (1.0)));
    for (int i = 0; i < 4; ++i)
        rig.run (ofxtest::sine (ofxtest::samples (1.0), 3000.0, -6.0));
    const auto b = rig.run (ofxtest::silence (ofxtest::samples (1.0)));
    const double drop = ofxtest::rmsDb (a.l) - ofxtest::rmsDb (b.l);
    std::printf ("    frozen: %.1f dB after 5 s\n", -drop);
    OFX_CHECK (std::abs (drop) < 6.0);
}

OFX_TEST (mix_zero_is_the_input_and_width_zero_is_mono)
{
    Rig<Plugin> rig;
    rig.set (ids::mix, 0.0f);
    const auto in = ofxtest::noise (ofxtest::samples (0.5), 0.5f, 3);
    OFX_CHECK (ofxtest::nearlyEqual (rig.run (in).l, in));
    Rig<Plugin> narrow;
    narrow.set (ids::width, 0.0f);
    narrow.set (ids::mix, 100.0f);
    const auto out = narrow.run (in);
    OFX_CHECK (ofxtest::nearlyEqual (out.l, out.r));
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
        rig.set (ids::levelB, 100.0f);
        rig.set (ids::diffusion, 100.0f);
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
        rig.set (ids::preSync, (float) choice);
        std::unique_ptr<juce::AudioProcessorEditor> editor (rig.proc.createEditor());
        std::vector<ofx::gui::OfxKnob*> knobs;
        findAll (*editor, knobs);
        int dimmed = 0;
        for (auto* k : knobs)
            dimmed += k->isEnabled() ? 0 : 1;
        OFX_CHECK (dimmed == (choice == 0 ? 0 : 1));
    }
}

OFX_TEST (long_tail_never_grows)
{
    const auto range = juce::SystemStats::getEnvironmentVariable ("OFX_LONG", {});
    if (range.isEmpty())
        return;
    const int first = range.upToFirstOccurrenceOf (":", false, false).getIntValue();
    const int last = range.fromFirstOccurrenceOf (":", false, false).getIntValue();
    // both voices at the same interval (their returns add up), all of the shimmer, the longest decay
    for (int interval = first; interval <= last; ++interval)
        for (int freeze = 0; freeze < 2; ++freeze)
        {
            Rig<Plugin> rig;
            rig.set (ids::pitchA, (float) interval);
            rig.set (ids::pitchB, (float) interval);
            rig.set (ids::levelB, 100.0f);
            rig.set (ids::amount, 100.0f);
            rig.set (ids::decay, 60.0f);
            rig.set (ids::mix, 100.0f);
            auto in = ofxtest::noise (ofxtest::samples (2.0), 0.5f, 7);
            rig.run (in);
            rig.set (ids::freeze, (float) freeze);
            const auto quiet = ofxtest::silence (ofxtest::samples (10.0));
            double levels[18], peak = 0.0, worstRise = -300.0, loudest = -300.0;
            for (int w = 0; w < 18; ++w)
            {
                const auto out = rig.run (quiet);
                levels[w] = ofxtest::rmsDb (out.l);
                if (juce::SystemStats::getEnvironmentVariable ("OFX_LONG_WINDOWS", {}).isNotEmpty())
                    std::printf ("      %d s: %.1f dB\n", 10 * w, levels[w]);
                peak = std::max (peak, (double) ofxtest::peakLinear (out.l));
                if (w % 3 == 2 && w > 2)
                {
                    const double now = blockDb (levels + w - 2), before = blockDb (levels + w - 5);
                    if (now > -90.0)
                        worstRise = std::max (worstRise, now - before);
                }
                if (w > 0 && levels[w] > -90.0)
                    loudest = std::max (loudest, levels[w] - levels[0]);
            }
            std::printf ("    %+3d st, freeze %d: %.1f dB -> %.1f dB after 3 min, largest 30 s rise %.2f dB, loudest later window %+.2f dB, peak %.2f\n", interval, freeze,
                         levels[0], levels[17], worstRise, loudest, peak);
            std::fflush (stdout);
            OFX_CHECK (worstRise < 0.5 && loudest < 0.5 && peak < 4.0);
        }
}

OFX_TEST (tail_does_not_grow_at_or_near_unison)
{
    // the short form of the long run below: one minute, the intervals that add up in the loop
    for (int interval : { -4, -1, 0 })
    {
        Rig<Plugin> rig;
        rig.set (ids::pitchA, (float) interval);
        rig.set (ids::pitchB, (float) interval);
        rig.set (ids::levelB, 100.0f);
        rig.set (ids::amount, 100.0f);
        rig.set (ids::decay, 60.0f);
        rig.set (ids::mix, 100.0f);
        rig.run (ofxtest::noise (ofxtest::samples (2.0), 0.5f, 7));
        double levels[9];
        for (auto& level : levels)
            level = ofxtest::rmsDb (rig.run (ofxtest::silence (ofxtest::samples (10.0))).l);
        for (int w = 1; w < 9; ++w)
            OFX_CHECK (levels[w] < levels[0] + 0.5);
        OFX_CHECK (blockDb (levels + 3) < blockDb (levels) && blockDb (levels + 6) < blockDb (levels + 3));
    }
}
