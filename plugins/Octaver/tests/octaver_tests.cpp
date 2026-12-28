// Tests of Officina Octaver (see SPEC.md). Run by CTest at 44.1 and 96 kHz.
#include <ofx/dsp/Fft.h>
#include <ofx/dsp/SvfFilter.h>
#include <ofx/test/ProcessorTests.h>

#include <OctaverEditor.h>

#include <NoteFollower.h>
#include <OctaverProcessor.h>

using namespace ofx::octaver;
using ofxtest::Rig;
using ofxtest::Signal;

namespace
{
using Plugin = OctaverProcessor;

/** Notes with eight partials falling as 1/h. */
Signal chord (const std::vector<double>& notes, double seconds)
{
    Signal s ((size_t) ofxtest::samples (seconds), 0.0f);
    for (double f : notes)
        for (int h = 1; h <= 8; ++h)
            for (size_t i = 0; i < s.size(); ++i)
            {
                const double t = (double) i / ofxtest::sampleRate();
                s[i] += (float) (std::sin (2.0 * ofxtest::kTestPi * h * f * t + 0.7 * h * h) * std::exp (-t * (0.5 + 0.15 * h)) / h);
            }
    const float scale = 0.4f / (float) ofxtest::peakLinear (s);
    for (auto& v : s)
        v *= scale;
    return s;
}

/** Power spectrum from 0.3 s on (Hann, zero padded). */
struct Spectrum
{
    explicit Spectrum (const Signal& s)
    {
        const int order = 19, size = 1 << order;
        ofx::dsp::Fft fft (order);
        std::vector<ofx::dsp::Cpx> buf ((size_t) size);
        const size_t from = (size_t) ofxtest::samples (0.3), len = std::min (s.size() - from, (size_t) ofxtest::samples (1.5));
        for (size_t i = 0; i < len && i < (size_t) size; ++i)
        {
            const double w = 0.5 - 0.5 * std::cos (2.0 * ofxtest::kTestPi * (double) i / (double) len);
            buf[i] = { w * (double) s[from + i], 0.0 };
        }
        fft.forward (buf.data());
        power.resize ((size_t) size / 2);
        for (size_t k = 0; k < power.size(); ++k)
            power[k] = buf[k].re * buf[k].re + buf[k].im * buf[k].im;
        binHz = ofxtest::sampleRate() / size;
    }
    double around (double hz) const
    {
        double sum = 0.0;
        for (long k = (long) ((hz - 2.0) / binHz); k <= (long) ((hz + 2.0) / binHz); ++k)
            if (k >= 0 && k < (long) power.size())
                sum += power[(size_t) k];
        return sum;
    }
    double total() const
    {
        double sum = 0.0;
        for (double v : power)
            sum += v;
        return sum;
    }
    std::vector<double> power;
    double binHz = 1.0;
};

/** Share of the output on the expected lines (every input partial times `ratio`) and spread of the note levels. */
std::pair<double, double> measure (const Signal& out, const std::vector<double>& notes, double ratio)
{
    const Spectrum sp (out);
    std::vector<double> lines;
    for (double f : notes)
        for (int h = 1; h <= 8; ++h)
            lines.push_back (f * h * ratio);
    std::sort (lines.begin(), lines.end());
    double on = 0.0, last = -100.0;
    for (double f : lines)
        if (f - last > 4.0)
        {
            on += sp.around (f);
            last = f;
        }
    double lo = 1.0e9, hi = -1.0e9;
    for (double f : notes)
    {
        const double db = 10.0 * std::log10 (sp.around (f * ratio) + 1.0e-30);
        lo = std::min (lo, db);
        hi = std::max (hi, db);
    }
    return { on / sp.total(), hi - lo };
}

void only (Rig<Plugin>& rig, int voice)
{
    for (int v = 0; v < kVoices; ++v)
    {
        rig.set (ids::on[v], v == voice ? 1.0f : 0.0f);
        rig.set (ids::level[v], 100.0f);
    }
}

/** A plucked string: the given harmonics, each dying a little faster than the one below. */
Signal pluck (double hz, const std::vector<double>& harmonics, double seconds, double sounding)
{
    Signal s ((size_t) ofxtest::samples (seconds), 0.0f);
    for (size_t i = 0; i < s.size(); ++i)
    {
        const double t = (double) i / ofxtest::sampleRate();
        double y = 0.0;
        for (size_t h = 0; h < harmonics.size(); ++h)
            y += harmonics[h] * std::exp (-t * (0.6 + 0.2 * (double) h)) * std::sin (2.0 * ofxtest::kTestPi * (double) (h + 1) * hz * t);
        s[i] = (float) (0.2 * y * std::min (1.0, t / 0.003) * (t < sounding ? 1.0 : std::exp (-(t - sounding) / 0.02)));
    }
    return s;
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
/** Share of the periods of `out` between two times (s) that are within 4 % of `hz`: upward crossings, with hysteresis. */
double periodsAt (const Signal& out, double from, double to, double hz)
{
    double peak = 0.0;
    for (int i = ofxtest::samples (from); i < ofxtest::samples (to); ++i)
        peak = std::max (peak, (double) std::abs (out[(size_t) i]));
    bool armed = false;
    int last = -1, all = 0, right = 0;
    for (int i = ofxtest::samples (from); i < ofxtest::samples (to); ++i)
    {
        if (out[(size_t) i] < -0.2 * peak)
            armed = true;
        else if (armed && out[(size_t) i] >= 0.0f)
        {
            armed = false;
            if (last >= 0)
            {
                ++all;
                right += std::abs (ofxtest::sampleRate() / (i - last) / hz - 1.0) < 0.04 ? 1 : 0;
            }
            last = i;
        }
    }
    return all > 0 ? (double) right / all : 0.0;
}
} // namespace

OFX_TEST (mono_sub_follows_short_bass_notes)
{
    // 0.2 s each, hardly a pause between them, the second harmonic stronger than the fundamental
    const std::vector<double> notes { 55.0, 73.42, 49.0, 82.41, 61.74, 98.0, 65.41 };
    Signal in;
    for (double hz : notes)
    {
        const auto one = pluck (hz, { 0.5, 1.0, 0.5, 0.3 }, 0.21, 0.18);
        in.insert (in.end(), one.begin(), one.end());
    }
    Rig<Plugin> rig;
    only (rig, kSub1);
    const auto out = rig.run (in).l;
    for (size_t k = 1; k < notes.size(); ++k)
    {
        const double at = 0.21 * (double) k;
        const double share = periodsAt (out, at + 0.085, at + 0.18, 0.5 * notes[k]);
        std::printf ("    %6.2f Hz: %.2f of the sub periods right from 85 ms on\n", notes[k], share);
        OFX_CHECK (share > 0.6);
    }
}

OFX_TEST (mono_sub_changes_note_without_click)
{
    // a slur: the pitch changes with no new attack, the phase of the string goes on
    Signal in ((size_t) ofxtest::samples (1.4), 0.0f);
    double phase = 0.0;
    for (size_t i = 0; i < in.size(); ++i)
    {
        const double t = (double) i / ofxtest::sampleRate();
        phase += 2.0 * ofxtest::kTestPi * (t < 0.6 ? 82.41 : 110.0) / ofxtest::sampleRate();
        in[i] = (float) (0.25 * std::min (1.0, t / 0.003) * (std::sin (phase) + 0.5 * std::sin (2.0 * phase)));
    }
    Rig<Plugin> rig;
    only (rig, kSub1);
    const auto out = rig.run (in).l;
    double steady = 0.0, step = 0.0;
    for (int i = ofxtest::samples (0.3); i < ofxtest::samples (1.35); ++i)
    {
        const double d = std::abs (out[(size_t) i] - out[(size_t) i - 1]);
        step = std::max (step, d);
        if (i < ofxtest::samples (0.6) || i > ofxtest::samples (1.0))
            steady = std::max (steady, d);
    }
    const double share = periodsAt (out, 0.75, 1.35, 55.0);
    std::printf ("    largest step %.4f, steady %.4f; %.2f of the new periods right\n", step, steady, share);
    OFX_CHECK (step < 1.5 * steady);
    OFX_CHECK (share > 0.9);
}

OFX_TEST (mono_sub_keeps_sounding_on_a_ringing_chord)
{
    // a note, then a chord left to ring: no clear pitch to follow, but the voice below must not go off
    Signal in ((size_t) ofxtest::samples (4.5), 0.0f);
    const double chord[] = { 110.0, 164.81, 220.0, 277.18, 329.63 };
    for (size_t i = 0; i < in.size(); ++i)
    {
        const double t = (double) i / ofxtest::sampleRate();
        double y = t < 0.5 ? 0.4 * std::sin (2.0 * ofxtest::kTestPi * 146.83 * t) : 0.0;
        if (t >= 0.5)
            for (double hz : chord)
                for (int h = 1; h <= 3; ++h)
                    y += 0.12 / h * std::exp (-(0.7 + 0.3 * h) * (t - 0.5)) * std::sin (2.0 * ofxtest::kTestPi * hz * h * (t - 0.5));
        in[i] = (float) y;
    }
    Rig<Plugin> rig;
    only (rig, kSub1);
    const auto out = rig.run (in).l;
    double worst = 0.0;
    for (double at = 0.75; at < 4.2; at += 0.25)
    {
        const auto part = [&] (const Signal& x) {
            return ofxtest::rmsDb (Signal (x.begin() + ofxtest::samples (at), x.begin() + ofxtest::samples (at + 0.25)));
        };
        worst = std::min (worst, part (out) - part (in));
    }
    std::printf ("    lowest level against the input %.1f dB\n", worst);
    OFX_CHECK (worst > -20.0);
}

OFX_TEST (mono_sub_ends_with_the_note)
{
    for (double hz : { 41.2, 82.41, 196.0 })
    {
        const auto in = pluck (hz, { 0.6, 1.0, 0.6, 0.3 }, 1.0, 0.5);
        Rig<Plugin> rig;
        only (rig, kSub1);
        const auto out = rig.run (in).l;
        const auto part = [&] (double from, double to) {
            return ofxtest::rmsDb (Signal (out.begin() + ofxtest::samples (from), out.begin() + ofxtest::samples (to)));
        };
        const double sounding = part (0.3, 0.5), after = part (0.65, 0.9);
        std::printf ("    %6.2f Hz: sub %.1f dB, %.1f dB after the note\n", hz, sounding, after);
        OFX_CHECK (after < sounding - 40.0);
    }
}

OFX_TEST (follower_hears_notes_down_to_the_low_b)
{
    // strings with a weak fundamental, one after the other: the right note, octave included, within 110 ms
    ofx::follow::NoteFollower follower;
    follower.prepare (ofxtest::sampleRate());
    for (double hz : { 30.87, 41.2, 55.0, 82.41, 43.65, 196.0, 98.0, 329.63, 659.26, 110.0 })
    {
        const auto in = pluck (hz, { 0.4, 1.0, 0.7, 0.3 }, 0.6, 0.5);
        int settled = -1, wrong = 0;
        for (int i = 0; i < ofxtest::samples (0.5); ++i)
        {
            follower.push (in[(size_t) i]);
            const bool right = follower.hz() > 0.0 && std::abs (12.0 * std::log2 (follower.hz() / hz)) < 0.5;
            if (right && settled < 0)
                settled = i;
            wrong += settled >= 0 && ! right ? 1 : 0;
        }
        std::printf ("    %7.2f Hz: heard after %.0f ms\n", hz, 1000.0 * settled / ofxtest::sampleRate());
        OFX_CHECK (settled >= 0 && settled < ofxtest::samples (0.11));
        OFX_CHECK (wrong == 0);
        for (int i = ofxtest::samples (0.5); i < (int) in.size(); ++i)
            follower.push (in[(size_t) i]);
    }
}

OFX_TEST (mono_sub_octave_stays_locked_under_strong_harmonics)
{
    for (double hz : { 41.2, 82.41, 110.0, 196.0 })
    {
        const auto in = pluck (hz, { 0.35, 1.0, 0.8, 0.4 }, 2.0, 1.8);
        Rig<Plugin> rig;
        only (rig, kSub1);
        const auto out = rig.run (in).l;
        // the sub octave repeats after two periods of the note, all through the decay
        const int lag = (int) std::lround (2.0 * ofxtest::sampleRate() / hz), width = 4 * lag;
        double worst = 1.0;
        for (int from = ofxtest::samples (0.25); from + width + lag < ofxtest::samples (1.7); from += width)
        {
            double xy = 0.0, xx = 0.0, yy = 0.0;
            for (int i = from; i < from + width; ++i)
            {
                const double a = out[(size_t) i], b = out[(size_t) (i + lag)];
                xy += a * b;
                xx += a * a;
                yy += b * b;
            }
            worst = std::min (worst, xy / std::sqrt (xx * yy + 1.0e-30));
        }
        std::printf ("    %g Hz: the sub repeats with %.3f at worst\n", hz, worst);
        OFX_CHECK (worst > 0.95);
    }
}

OFX_TEST (octaves_of_single_notes_and_chords)
{
    struct Case
    {
        const char* name;
        std::vector<double> notes;
    };
    const Case cases[] = { { "E2", { 82.41 } }, { "A3", { 220.0 } }, { "power", { 110.0, 164.81 } },
                           { "A major", { 110.0, 138.59, 164.81 } }, { "E chord", { 82.41, 123.47, 164.81, 207.65, 246.94, 329.63 } } };
    for (const auto& c : cases)
    {
        const auto in = chord (c.notes, 2.0);
        const double ratio[kVoices] = { 0.25, 0.5, 1.0, 2.0, 4.0 };
        std::printf ("    %-8s", c.name);
        for (int v : { kSub2, kSub1, kUp1, kUp2 })
        {
            Rig<Plugin> rig;
            rig.set (ids::engine, (float) kPolyEngine);
            only (rig, v);
            const auto out = rig.run (in);
            const auto m = measure (out.l, c.notes, ratio[v]);
            std::printf ("  x%.2f: %.3f on lines, spread %.1f dB, %.1f dB re in |", ratio[v], m.first, m.second,
                         ofxtest::rmsDb (out.l) - ofxtest::rmsDb (in));
            // phase multipliers also make sum and difference tones between partials that share a band
            if (v == kSub1)
                OFX_CHECK (m.first > (c.notes.size() > 1 ? 0.9 : 0.97) && m.second < 6.0);
            if (v == kSub2)
                OFX_CHECK (m.first > 0.75 && m.second < 9.0);
            if (v == kUp1)
                OFX_CHECK (m.first > (c.notes.size() > 1 ? 0.7 : 0.9));
        }
        std::printf ("\n");
    }
}

OFX_TEST (mono_engine_follows_one_note)
{
    for (double f : { 82.41, 146.83, 329.63 })
    {
        const auto in = chord ({ f }, 2.0);
        Rig<Plugin> rig;
        only (rig, kSub1);
        const auto m = measure (rig.run (in).l, { f }, 0.5);
        std::printf ("    %.1f Hz: %.3f of the sub on the lines of f/2\n", f, m.first);
        OFX_CHECK (m.first > 0.9);
    }
}

OFX_TEST (direct_alone_is_the_input)
{
    Rig<Plugin> rig;
    only (rig, kDry);
    const auto in = ofxtest::noise (ofxtest::samples (0.5), 0.5f, 3);
    OFX_CHECK (ofxtest::nearlyEqual (rig.run (in).l, in));
}

OFX_TEST (engine_switch_does_not_click)
{
    Rig<Plugin> rig;
    const auto in = ofxtest::sine (ofxtest::samples (0.5), 220.0, -12.0);
    const auto a = rig.run (in);
    rig.set (ids::engine, (float) kPolyEngine);
    const auto b = rig.run (in);
    double ref = 0.0, step = 0.0;
    for (size_t i = a.l.size() / 2; i < a.l.size(); ++i)
        ref = std::max (ref, (double) std::abs (a.l[i] - a.l[i - 1]));
    for (size_t i = 1; i < b.l.size(); ++i)
        step = std::max (step, (double) std::abs (b.l[i] - b.l[i - 1]));
    std::printf ("    largest step %.4f, steady %.4f\n", step, ref);
    OFX_CHECK (step < 2.0 * ref);
}

OFX_TEST (cpu)
{
    if (ofxtest::skipCpuCheck())
        return;
    const auto in = ofxtest::noise (ofxtest::samples (4.0), 0.3f, 5);
    for (int engine = 0; engine < 2; ++engine)
    {
        double best = 1.0e9;
        for (int k = 0; k < 3; ++k)
        {
            Rig<Plugin> rig;
            rig.set (ids::engine, (float) engine);
            for (int v = 0; v < kVoices; ++v)
                rig.set (ids::level[v], 100.0f);
            const double start = juce::Time::getMillisecondCounterHiRes();
            rig.run (in);
            best = std::min (best, (juce::Time::getMillisecondCounterHiRes() - start) / 40.0);
        }
        std::printf ("    %s, five voices: %.2f %% of one core\n", engine == 0 ? "mono" : "poly", best);
        OFX_CHECK (best <= (engine == 0 ? 12.0 : 30.0)); // a guard against runaway cost
    }
}

OFX_TEST (fuzz) { ofxtest::checkFuzz<Plugin>(); }
OFX_TEST (state_round_trip) { ofxtest::checkStateRoundTrip<Plugin>(); }
OFX_TEST (mono_switch) { ofxtest::checkMonoSwitch<Plugin>(); }
OFX_TEST (bypass) { ofxtest::checkBypass<Plugin>(); }
OFX_TEST (latency) { ofxtest::checkLatencyMatchesImpulse<Plugin> ([] (Rig<Plugin>& r) { only (r, kDry); }); }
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

OFX_TEST (mouse_clicks_the_voice_switches_and_the_engine)
{
    Rig<Plugin> rig;
    std::unique_ptr<juce::AudioProcessorEditor> editor (rig.proc.createEditor());
    std::vector<ofx::uikit::LampSwitch*> switches;
    std::vector<ofx::uikit::Segmented*> engines;
    findAll (*editor, switches);
    findAll (*editor, engines);
    OFX_CHECK (switches.size() == kVoices && engines.size() == 1);
    if (switches.size() != kVoices || engines.size() != 1)
        return;
    auto value = [&] (const char* id) { return rig.proc.getState().getRawParameterValue (id)->load(); };
    for (int v = 0; v < kVoices; ++v)
    {
        const juce::Point<float> middle (switches[(size_t) v]->getWidth() * 0.5f, switches[(size_t) v]->getHeight() * 0.5f);
        click (*switches[(size_t) v], middle);
        OFX_CHECK (value (ids::on[v]) < 0.5f);
        click (*switches[(size_t) v], middle);
        OFX_CHECK (value (ids::on[v]) > 0.5f);
    }
    for (int k : { 1, 0 })
    {
        click (*engines[0], { engines[0]->getWidth() * (0.25f + 0.5f * (float) k), engines[0]->getHeight() * 0.5f });
        OFX_CHECK ((int) value (ids::engine) == k);
    }
}
