// Tests of Officina Pitch Correction (see plugins/PitchCorrection/SPEC.md). Run by CTest at 44.1 and 96 kHz.
#include <ofx/dsp/PitchDetector.h>
#include <ofx/test/ProcessorTests.h>

#include <PitchCorrectionIds.h>
#include <PitchCorrectionEditor.h>
#include <PitchCorrectionProcessor.h>
#include <PitchCorrectionTarget.h>

#include <chrono>
#include <functional>

using namespace ofx::pitchcorrection;
using ofxtest::Rig;
using ofxtest::Signal;

namespace
{
using Plugin = PitchCorrectionProcessor;
enum class Wave { Sine, Saw, Vowel };

double fsr() { return ofxtest::sampleRate(); }

/** Phase-continuous test voice: f (t) in Hz. Saw = band-limited sawtooth; Vowel = saw through three resonators. */
Signal voice (Wave w, double seconds, const std::function<double (double)>& f, double amp = 0.4, double formantScale = 1.0)
{
    const int n = (int) (seconds * fsr());
    Signal out ((size_t) n);
    double ph = 0.0;
    double y1[3] = { 0, 0, 0 }, y2[3] = { 0, 0, 0 };
    const double fc[3] = { 700.0, 1220.0, 2600.0 }, bw[3] = { 90.0, 110.0, 160.0 };
    double c1[3], c2[3], gn[3];
    for (int k = 0; k < 3; ++k)
    {
        const double r = std::exp (-ofxtest::kTestPi * bw[k] * formantScale / fsr());
        c1[k] = 2.0 * r * std::cos (2.0 * ofxtest::kTestPi * fc[k] * formantScale / fsr());
        c2[k] = -r * r;
        gn[k] = 1.0 - r;
    }
    for (int i = 0; i < n; ++i)
    {
        const double fi = f ((double) i / fsr());
        double s = 0.0;
        if (w == Wave::Sine)
            s = std::sin (2.0 * ofxtest::kTestPi * ph);
        else
        {
            for (int h = 1; h * fi < 0.45 * fsr() && h < 80; ++h)
                s += std::sin (2.0 * ofxtest::kTestPi * h * ph) / h;
            if (w == Wave::Vowel)
            {
                double x = s * 0.8, acc = 0.0;
                for (int k = 0; k < 3; ++k)
                {
                    const double y = gn[k] * x + c1[k] * y1[k] + c2[k] * y2[k];
                    y2[k] = y1[k];
                    y1[k] = y;
                    acc += y;
                }
                s = acc * 3.0;
            }
        }
        out[(size_t) i] = (float) (amp * s);
        ph += fi / fsr();
        ph -= std::floor (ph);
    }
    return out;
}

double hzOfMidi (double m, double ref = 440.0) { return ref * std::pow (2.0, (m - 69.0) / 12.0); }
double cents (double a, double b) { return 1200.0 * std::log2 (a / b); }

/** Pitch near `expect` from the correlation at a lag of K periods, parabolic peak. */
double pitchNear (const Signal& y, size_t from, size_t len, double expect)
{
    const double fs = fsr();
    const int K = std::max (1, (int) (0.03 * expect));
    const double lag0 = K * fs / expect;
    std::vector<double> c;
    const int lo = (int) (lag0 * 0.97), hi = (int) (lag0 * 1.03) + 1;
    int bi = 0;
    for (int l = lo; l <= hi; ++l)
    {
        double d = 0, e1 = 0, e2 = 0;
        for (size_t i = 0; i < len; ++i)
        {
            const double a = y[from + i], b = y[from + i + (size_t) l];
            d += a * b;
            e1 += a * a;
            e2 += b * b;
        }
        c.push_back (d / std::sqrt (e1 * e2 + 1.0e-30));
        if (c.back() > c[(size_t) bi])
            bi = (int) c.size() - 1;
    }
    double fr = 0.0;
    if (bi > 0 && bi + 1 < (int) c.size())
    {
        const double a = c[(size_t) bi - 1], b = c[(size_t) bi], cc = c[(size_t) bi + 1];
        const double den = a - 2 * b + cc;
        if (den < -1.0e-12)
            fr = 0.5 * (a - cc) / den;
    }
    return K * fs / ((double) lo + bi + fr);
}

/** Pitch track in cents (relative to `ref`) of a signal, every ~2 ms, with the library detector. */
std::vector<double> pitchTrack (const Signal& y, size_t from, double ref, double minHz, double maxHz)
{
    ofx::dsp::PitchDetector d;
    ofx::dsp::PitchDetector::Config c;
    c.minHz = minHz;
    c.maxHz = maxHz;
    c.hopSeconds = 0.002;
    c.periodsInWindow = 2.2;
    d.prepare (fsr(), c);
    std::vector<double> t;
    for (size_t i = from; i < y.size(); ++i)
        if (d.push ((double) y[i]) && d.get().voiced)
            t.push_back (cents (d.get().hz, ref));
    return t;
}

double depthOf (std::vector<double> t)
{
    if (t.size() < 20)
        return 0.0;
    std::sort (t.begin(), t.end());
    return 0.5 * (t[(size_t) ((double) t.size() * 0.95)] - t[(size_t) ((double) t.size() * 0.05)]);
}

/** Runs the plugin (stereo identical). */
Signal runPlugin (Rig<Plugin>& rig, const Signal& in, int block = 480)
{
    return rig.run (in, in, nullptr, nullptr, block).l;
}

Signal delayed (const Signal& x, int d)
{
    Signal r (x.size(), 0.0f);
    for (size_t i = (size_t) d; i < x.size(); ++i)
        r[i] = x[i - (size_t) d];
    return r;
}

int latencySamples() { return (int) std::lround (0.025 * fsr()); }

void setRange (Rig<Plugin>& rig, double f0)
{
    rig.set (ids::range, f0 < 150.0 ? (float) kLowVoice : (float) kMidVoice);
    if (f0 > 700.0)
        rig.set (ids::range, (float) kHighVoice);
}

/** Spectral envelope peak (Hz) between lo and hi, by LPC of the decimated signal. */
double formantPeak (const Signal& y, size_t from, double lo, double hi)
{
    const int dec = std::max (1, (int) (fsr() / 12000.0));
    const double fsd = fsr() / dec;
    const int n = (int) (0.15 * fsd);
    std::vector<double> x ((size_t) n);
    for (int i = 0; i < n; ++i)
    {
        double s = 0.0;
        for (int k = 0; k < dec; ++k)
            s += (double) y[from + (size_t) (i * dec + k)];
        x[(size_t) i] = s / dec;
    }
    for (int i = n - 1; i > 0; --i)
        x[(size_t) i] -= 0.9 * x[(size_t) i - 1];
    for (int i = 0; i < n; ++i)
        x[(size_t) i] *= 0.5 - 0.5 * std::cos (2.0 * ofxtest::kTestPi * i / (n - 1));
    const int order = 14;
    std::vector<double> r ((size_t) order + 1, 0.0);
    for (int l = 0; l <= order; ++l)
        for (int i = l; i < n; ++i)
            r[(size_t) l] += x[(size_t) i] * x[(size_t) (i - l)];
    r[0] *= 1.0001;
    std::vector<double> a ((size_t) order + 1, 0.0), tmp ((size_t) order + 1);
    a[0] = 1.0;
    double err = r[0];
    for (int i = 1; i <= order; ++i)
    {
        double acc = r[(size_t) i];
        for (int j = 1; j < i; ++j)
            acc += a[(size_t) j] * r[(size_t) (i - j)];
        const double k = -acc / err;
        tmp = a;
        for (int j = 1; j < i; ++j)
            a[(size_t) j] = tmp[(size_t) j] + k * tmp[(size_t) (i - j)];
        a[(size_t) i] = k;
        err *= 1.0 - k * k;
    }
    double best = -1.0, bestF = 0.0;
    for (double f = lo; f <= hi; f += 2.0)
    {
        double re = 0.0, im = 0.0;
        for (int j = 0; j <= order; ++j)
        {
            re += a[(size_t) j] * std::cos (2.0 * ofxtest::kTestPi * f * j / fsd);
            im -= a[(size_t) j] * std::sin (2.0 * ofxtest::kTestPi * f * j / fsd);
        }
        const double m = 1.0 / std::sqrt (re * re + im * im);
        if (m > best)
            best = m, bestF = f;
    }
    return bestF;
}
} // namespace

// ------------------------------------------------------------------------------------------ pure logic
OFX_TEST (scales_and_note_sets)
{
    bool custom[12] = {};
    custom[1] = custom[6] = true;
    const NoteSet maj = makeNoteSet (2, kMajor, custom); // D major: D E F# G A B C#
    const int expect[7] = { 2, 4, 6, 7, 9, 11, 1 };
    int count = 0;
    for (int i = 0; i < 12; ++i)
        count += maj.allowed[i] ? 1 : 0;
    OFX_CHECK (count == 7);
    for (int e : expect)
        OFX_CHECK (maj.allowed[e]);
    const NoteSet cus = makeNoteSet (0, kCustom, custom);
    OFX_CHECK (cus.allowed[1] && cus.allowed[6] && ! cus.allowed[0]);
    bool none[12] = {};
    OFX_CHECK (! makeNoteSet (0, kCustom, none).any());
    OFX_CHECK (makeNoteSet (5, kChromatic, none).any());
}

OFX_TEST (italian_note_names)
{
    auto& t = ofx::core::Translations::get();
    Rig<Plugin> rig;
    t.setLanguage (ofx::Language::Italian, false);
    OFX_CHECK (t.translate ("note.C") == "Do" && t.translate ("note.A") == "La" && t.translate ("note.B") == "Si");
    OFX_CHECK (t.translate ("choice.G#") == "Sol#");
    t.setLanguage (ofx::Language::English, false);
}

// ------------------------------------------------------------------------------------------ pitch correction
OFX_TEST (hard_correction_lands_within_five_cents)
{
    double worst = 0.0;
    const char* names[3] = { "sine", "saw", "vowel" };
    for (int wi = 0; wi < 3; ++wi)
        for (double f0 : { 110.0, 220.0, 440.0 })
            for (double det : { -49.0, -30.0, -10.0, 10.0, 30.0, 49.0 })
            {
                Rig<Plugin> rig;
                rig.set (ids::speed, 0.0f);
                setRange (rig, f0);
                const double fin = f0 * std::pow (2.0, det / 1200.0);
                const auto in = voice ((Wave) wi, 1.1, [=] (double) { return fin; });
                const auto out = runPlugin (rig, in);
                const size_t from = (size_t) (0.45 * fsr());
                const double got = pitchNear (out, from, (size_t) (0.3 * fsr()), f0);
                const double err = cents (got, f0);
                worst = std::max (worst, std::abs (err));
                if (std::abs (err) > 5.0)
                    std::printf ("    %s %.0f Hz detune %+.0f: error %+.2f cents\n", names[wi], f0, det, err);
                OFX_CHECK (std::abs (err) <= 5.0);
            }
    std::printf ("    worst error %.2f cents\n", worst);
}

OFX_TEST (note_already_right_is_left_alone)
{
    for (int wi = 0; wi < 3; ++wi)
        for (double f0 : { 110.0, 220.0, 440.0 })
        {
            Rig<Plugin> rig;
            setRange (rig, f0);
            const auto in = voice ((Wave) wi, 1.2, [=] (double) { return f0; });
            const auto out = runPlugin (rig, in);
            const size_t from = (size_t) (0.5 * fsr());
            const double got = pitchNear (out, from, (size_t) (0.3 * fsr()), f0);
            const double lvl = ofxtest::rmsDb (out, from) - ofxtest::rmsDb (in, from - (size_t) latencySamples());
            std::printf ("    wave %d %.0f Hz: pitch change %+.2f cents, level %+.3f dB\n", wi, f0, cents (got, f0), lvl);
            OFX_CHECK (std::abs (cents (got, f0)) < 3.0);
            OFX_CHECK (std::abs (lvl) < 0.3);
        }
}

OFX_TEST (noise_is_the_delayed_input)
{
    Rig<Plugin> rig;
    const auto in = ofxtest::noise (ofxtest::samples (1.0), 0.3f, 8);
    const auto out = runPlugin (rig, in);
    const auto ref = delayed (in, latencySamples());
    const size_t from = (size_t) (0.1 * fsr());
    const Signal a (out.begin() + (long) from, out.end()), b (ref.begin() + (long) from, ref.end());
    const double nd = ofxtest::nullDb (a, b);
    std::printf ("    noise null %.1f dB\n", nd);
    OFX_CHECK (nd < -60.0);
}

OFX_TEST (amount_zero_and_no_transpose_is_the_delayed_input)
{
    Rig<Plugin> rig;
    rig.set (ids::amount, 0.0f);
    const auto in = voice (Wave::Vowel, 1.5, [] (double t) { return 150.0 * std::pow (2.0, 0.03 * std::sin (2.0 * 3.14159 * 5.0 * t)); });
    const auto out = runPlugin (rig, in);
    const auto ref = delayed (in, latencySamples());
    const size_t from = (size_t) (0.1 * fsr());
    const Signal a (out.begin() + (long) from, out.end()), b (ref.begin() + (long) from, ref.end());
    const double nd = ofxtest::nullDb (a, b);
    std::printf ("    amount 0: null %.1f dB\n", nd);
    OFX_CHECK (nd < -60.0);
}

OFX_TEST (glissando_has_no_octave_jumps)
{
    Rig<Plugin> rig;
    rig.set (ids::amount, 0.0f);
    rig.set (ids::range, (float) kInstrument);
    for (Wave w : { Wave::Saw, Wave::Vowel })
    {
        const auto in = voice (w, 3.0, [] (double t) { return 200.0 * std::pow (2.0, t / 3.0); });
        double prev = -1.0, worst = 0.0, lo = 1e9, hi = -1e9;
        int voiced = 0, total = 0;
        const int block = 128;
        for (size_t pos = 0; pos + (size_t) block <= in.size(); pos += (size_t) block)
        {
            Signal b (in.begin() + (long) pos, in.begin() + (long) pos + block);
            rig.run (b, block);
            const auto r = rig.proc.getReading();
            ++total;
            if (r.detected > 0.0f)
            {
                ++voiced;
                if (prev > 0.0)
                    worst = std::max (worst, std::abs ((double) r.detected - prev));
                prev = r.detected;
                lo = std::min (lo, (double) r.detected);
                hi = std::max (hi, (double) r.detected);
            }
        }
        std::printf ("    wave %d: voiced %d/%d, largest step %.2f st, range %.1f..%.1f\n", (int) w, voiced, total, worst, lo, hi);
        OFX_CHECK (worst < 1.0);
        OFX_CHECK (voiced > total * 3 / 4);
        OFX_CHECK (hi - lo > 10.0 && hi - lo < 14.0);
        rig.proc.releaseResources();
        rig.proc.prepareToPlay (fsr(), 4096);
    }
}

OFX_TEST (vibrato_depth_is_kept_or_flattened)
{
    const double f0 = 220.0;
    const auto in = voice (Wave::Saw, 3.0, [=] (double t) { return f0 * std::pow (2.0, 40.0 / 1200.0 * std::sin (2.0 * ofxtest::kTestPi * 5.5 * t)); });
    const size_t from = (size_t) (1.2 * fsr());
    const double dIn = depthOf (pitchTrack (Signal (in.begin() + (long) from, in.end()), 0, f0, 100.0, 700.0));
    {
        Rig<Plugin> rig;
        rig.set (ids::speed, 100.0f);
        const auto out = runPlugin (rig, in);
        const double dOut = depthOf (pitchTrack (out, from, f0, 100.0, 700.0));
        std::printf ("    speed 100: input depth %.1f cents, output %.1f (%.0f %%)\n", dIn, dOut, 100.0 * dOut / dIn);
        OFX_CHECK (std::abs (dOut / dIn - 1.0) <= 0.2);
    }
    {
        Rig<Plugin> rig;
        rig.set (ids::speed, 0.0f);
        rig.set (ids::vibrato, 0.0f);
        const auto out = runPlugin (rig, in);
        const double dOut = depthOf (pitchTrack (out, from, f0, 100.0, 700.0));
        std::printf ("    vibrato 0, speed 0: output depth %.1f cents\n", dOut);
        OFX_CHECK (dOut < 8.0);
    }
}

OFX_TEST (formant_preserve_moves_or_follows_the_formants)
{
    const double f0 = 130.0;
    const double ratio = std::pow (2.0, 4.0 / 12.0);
    const auto in = voice (Wave::Vowel, 1.5, [=] (double) { return f0; });
    // reference: the same vowel sung at f0 * ratio with formants kept (on) or moved by the ratio (off)
    const auto keep = voice (Wave::Vowel, 1.5, [=] (double) { return f0 * ratio; });
    const auto move = voice (Wave::Vowel, 1.5, [=] (double) { return f0 * ratio; }, 0.4, ratio);
    const size_t from = (size_t) (0.9 * fsr());
    const double fin = formantPeak (in, from, 300.0, 1100.0);
    const double fkeep = formantPeak (keep, from, 300.0, 1100.0), fmove = formantPeak (move, from, 300.0, 1100.0);
    for (bool on : { true, false })
    {
        Rig<Plugin> rig;
        rig.set (ids::amount, 0.0f);
        rig.set (ids::transpose, 4.0f);
        rig.set (ids::formant, on ? 1.0f : 0.0f);
        const auto out = runPlugin (rig, in);
        const double fout = formantPeak (out, from, 300.0, 1100.0);
        std::printf ("    formant %s: peak %.0f -> %.0f Hz (x%.3f; reference %.0f, %.0f; ratio %.3f)\n", on ? "on" : "off", fin, fout, fout / fin, fkeep, fmove, ratio);
        if (on)
            OFX_CHECK (std::abs (fout / fin - 1.0) < 0.06);
        else
            OFX_CHECK (std::abs (fout / fmove - 1.0) < 0.06 && fout / fin > 1.12);
    }
}

OFX_TEST (steps_between_notes_do_not_click)
{
    for (double det : { 0.0, 30.0 })
    {
        Rig<Plugin> rig;
        const double a = 220.0 * std::pow (2.0, det / 1200.0), b = 261.6256 * std::pow (2.0, det / 1200.0), c = 196.0 * std::pow (2.0, det / 1200.0);
        const auto in = voice (Wave::Vowel, 2.4, [=] (double t) { return t < 0.8 ? a : (t < 1.6 ? b : c); });
        const auto out = runPlugin (rig, in);
        const size_t from = (size_t) (0.3 * fsr());
        auto step = [&] (const Signal& s)
        {
            double m = 0.0;
            for (size_t i = from + 1; i < s.size(); ++i)
                m = std::max (m, (double) std::abs (s[i] - s[i - 1]));
            return m;
        };
        std::printf ("    detune %.0f: largest step in %.4f out %.4f\n", det, step (in), step (out));
        OFX_CHECK (step (out) < 2.0 * step (in));
    }
}

OFX_TEST (harmonic_purity_of_a_corrected_saw)
{
    for (double f0 : { 130.0, 220.0, 330.0 })
    {
        Rig<Plugin> rig;
        rig.set (ids::speed, 0.0f);
        const double fin = f0 * std::pow (2.0, 30.0 / 1200.0);
        const auto in = voice (Wave::Saw, 1.3, [=] (double) { return fin; });
        const auto out = runPlugin (rig, in);
        const size_t from = (size_t) (0.6 * fsr());
        auto fitEnergy = [&] (double fq, size_t len, int maxH)
        {
            double fitted = 0.0;
            for (int h = 1; h <= maxH && h * fq < 0.45 * fsr(); ++h)
            {
                double sc = 0.0, ss = 0.0;
                for (size_t i = 0; i < len; ++i)
                {
                    const double ph = 2.0 * ofxtest::kTestPi * h * fq * (double) i / fsr();
                    sc += out[from + i] * std::cos (ph);
                    ss += out[from + i] * std::sin (ph);
                }
                fitted += 2.0 * (sc * sc + ss * ss) / (double) len;
            }
            return fitted;
        };
        // the frequency is refined by maximising the energy of the first harmonics (phase errors grow with the order)
        const double note = 440.0 * std::pow (2.0, std::round (12.0 * std::log2 (f0 / 440.0)) / 12.0);
        double lo = note * (1.0 - 4.0e-4), hi = note * (1.0 + 4.0e-4);
        const size_t lenSearch = (size_t) (0.3 * fsr());
        for (int it = 0; it < 28; ++it)
        {
            const double m1 = lo + (hi - lo) / 3.0, m2 = hi - (hi - lo) / 3.0;
            if (fitEnergy (m1, lenSearch, 12) < fitEnergy (m2, lenSearch, 12))
                lo = m1;
            else
                hi = m2;
        }
        const double f = 0.5 * (lo + hi);
        const size_t len = (size_t) std::lround ((double) (int) (0.3 * f) * fsr() / f); // whole periods
        double total = 0.0;
        for (size_t i = 0; i < len; ++i)
            total += (double) out[from + i] * out[from + i];
        const double fitted = fitEnergy (f, len, 1000);
        const double resid = ofxtest::toDb (std::sqrt (std::max (0.0, total - fitted) / total));
        const auto trk = pitchTrack (out, from, f0, 100.0, 700.0);
        std::printf ("    %.0f Hz: inharmonic residual %.1f dB (pitch track spread %.2f cents)\n", f0, resid, depthOf (trk));
        OFX_CHECK (resid < -35.0);
    }
}

OFX_TEST (midi_note_is_the_target)
{
    Rig<Plugin> rig;
    rig.set (ids::midi, 1.0f);
    rig.set (ids::speed, 0.0f);
    const double fin = 220.0 * std::pow (2.0, 20.0 / 1200.0);
    const auto in = voice (Wave::Saw, 1.4, [=] (double) { return fin; });
    rig.midi.addEvent (juce::MidiMessage::noteOn (1, 60, 1.0f), 0);
    const auto out = runPlugin (rig, in);
    const double target = hzOfMidi (60.0);
    const double got = pitchNear (out, (size_t) (0.7 * fsr()), (size_t) (0.4 * fsr()), target);
    std::printf ("    MIDI note 60: error %+.2f cents\n", cents (got, target));
    OFX_CHECK (std::abs (cents (got, target)) < 5.0);

    // no note: the signal is left alone
    Rig<Plugin> rig2;
    rig2.set (ids::midi, 1.0f);
    const auto out2 = runPlugin (rig2, in);
    const auto ref = delayed (in, latencySamples());
    const size_t from = (size_t) (0.3 * fsr());
    const Signal a (out2.begin() + (long) from, out2.end()), b (ref.begin() + (long) from, ref.end());
    OFX_CHECK (ofxtest::nullDb (a, b) < -60.0);
}

OFX_TEST (note_released_during_bypass_is_released)
{
    Rig<Plugin> rig;
    rig.set (ids::midi, 1.0f);
    rig.set (ids::speed, 0.0f);
    const double fin = 220.0;
    const auto in = voice (Wave::Saw, 1.0, [=] (double) { return fin; });
    rig.midi.addEvent (juce::MidiMessage::noteOn (1, 60, 1.0f), 0);
    const auto held = runPlugin (rig, in);
    rig.midi.clear(); // the rig sends its events again with every block
    rig.set (ofx::core::suite_ids::bypass, 1.0f);
    runPlugin (rig, in);
    juce::AudioBuffer<float> one (2, 64);
    one.clear();
    juce::MidiBuffer off;
    off.addEvent (juce::MidiMessage::noteOff (1, 60), 0);
    rig.proc.processBlock (one, off);
    rig.set (ofx::core::suite_ids::bypass, 0.0f);
    const auto out = runPlugin (rig, in);
    const size_t from = (size_t) (0.5 * fsr()), len = (size_t) (0.4 * fsr());
    OFX_CHECK (std::abs (cents (pitchNear (held, from, len, hzOfMidi (60.0)), hzOfMidi (60.0))) < 5.0);
    OFX_CHECK (std::abs (cents (pitchNear (out, from, len, fin), fin)) < 5.0);
}

OFX_TEST (scale_restricts_the_targets)
{
    Rig<Plugin> rig;
    rig.set (ids::speed, 0.0f);
    rig.set (ids::scale, (float) kMajor); // C major: C# is not allowed, nearest are C and D
    const double fin = 261.6256 * std::pow (2.0, 1.3 / 12.0); // 1.3 semitones above C4: a chromatic scale would pick C#
    const auto in = voice (Wave::Saw, 1.0, [=] (double) { return fin; });
    const auto out = runPlugin (rig, in);
    const double got = pitchNear (out, (size_t) (0.5 * fsr()), (size_t) (0.3 * fsr()), 293.66);
    const double c4 = 261.6256, d4 = 293.6648;
    const double e = std::abs (cents (got, d4));
    (void) c4;
    std::printf ("    C major, input 1.3 st above C: lands %.1f Hz (%.1f cents from D)\n", got, e);
    OFX_CHECK (e < 5.0);
}

OFX_TEST (output_does_not_depend_on_block_size)
{
    const auto in = voice (Wave::Vowel, 1.2, [] (double t) { return 180.0 * std::pow (2.0, (0.04 + 0.02 * t) * std::sin (2.0 * 3.14159 * 5.0 * t)); });
    Rig<Plugin> a, b;
    for (auto* r : { &a, &b })
        r->set (ids::speed, 20.0f);
    const auto o1 = a.run (in, in, nullptr, nullptr, 480).l;
    const auto o2 = b.run (in, in, nullptr, nullptr, std::vector<int> { 64, 1, 127, 333, 17, 1024 }).l;
    double worst = 0.0;
    for (size_t i = 0; i < o1.size(); ++i)
        worst = std::max (worst, (double) std::abs (o1[i] - o2[i]));
    std::printf ("    largest difference between block sizes %.2e\n", worst);
    OFX_CHECK (worst < 1.0e-5);
}

OFX_TEST (latency_is_constant)
{
    for (int r = 0; r < kNumRanges; ++r)
    {
        Rig<Plugin> rig;
        rig.set (ids::range, (float) r);
        OFX_CHECK (rig.proc.getLatencySamples() == latencySamples());
    }
}

OFX_TEST (defaults)
{
    Rig<Plugin> rig;
    OFX_CHECK_NEAR (rig.get (ids::speed), 40.0, 1e-6);
    OFX_CHECK_NEAR (rig.get (ids::amount), 100.0, 1e-6);
    OFX_CHECK_NEAR (rig.get (ids::vibrato), 100.0, 1e-6);
    OFX_CHECK_NEAR (rig.get (ids::reference), 440.0, 1e-3);
    OFX_CHECK_NEAR (rig.get (ids::range), (double) kMidVoice, 1e-6);
    OFX_CHECK_NEAR (rig.get (ids::formant), 1.0, 1e-6);
    OFX_CHECK_NEAR (rig.get (ids::midi), 0.0, 1e-6);
}

OFX_TEST (fuzz) { ofxtest::checkFuzz<Plugin>(); }
OFX_TEST (state_round_trip) { ofxtest::checkStateRoundTrip<Plugin>(); }
OFX_TEST (mono_switch) { ofxtest::checkMonoSwitch<Plugin>(); }
OFX_TEST (bypass) { ofxtest::checkBypass<Plugin>(); }
OFX_TEST (latency) { ofxtest::checkLatencyMatchesImpulse<Plugin>(); }
OFX_TEST (translations) { ofxtest::checkTranslations<Plugin>(); }
OFX_TEST (parameter_text) { ofxtest::checkParameterText<Plugin>(); }
OFX_TEST (presets_process) { ofxtest::checkPresetsProcess<Plugin>(); }
OFX_TEST (editor_renders) { ofxtest::checkEditorRenders<Plugin>(); }

OFX_TEST (processing_cost_information)
{
    if (ofxtest::skipCpuCheck())
        return;
    Rig<Plugin> rig;
    const auto in = voice (Wave::Vowel, 2.0, [] (double t) { return 200.0 * std::pow (2.0, 0.02 * std::sin (6.0 * t)); });
    const auto t0 = std::chrono::steady_clock::now();
    runPlugin (rig, in);
    const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    std::printf ("    cost: %.1f %% of one core (2 s of voice in %.3f s)\n", 100.0 * sec / 2.0, sec);
}

OFX_TEST (demo_wav_files)
{
    const auto dir = juce::SystemStats::getEnvironmentVariable ("OFX_SNAPSHOT_DIR", {});
    if (dir.isEmpty())
        return;
    auto write = [&] (const char* name, const Signal& s)
    {
        juce::File f = juce::File (dir).getChildFile (name);
        f.getParentDirectory().createDirectory();
        f.deleteFile();
        juce::FileOutputStream os (f);
        if (! os.openedOk())
            return;
        const int n = (int) s.size(), rate = (int) fsr();
        os.write ("RIFF", 4);
        os.writeInt (36 + n * 2);
        os.write ("WAVEfmt ", 8);
        os.writeInt (16);
        os.writeShort (1);
        os.writeShort (1);
        os.writeInt (rate);
        os.writeInt (rate * 2);
        os.writeShort (2);
        os.writeShort (16);
        os.write ("data", 4);
        os.writeInt (n * 2);
        for (float v : s)
            os.writeShort ((short) juce::jlimit (-32767, 32767, juce::roundToInt (v * 32767.0f)));
    };
    const auto vowel = voice (Wave::Vowel, 3.0, [] (double t) { return 200.0 * std::pow (2.0, (0.35 + 0.1 * std::sin (2.0 * 3.14159 * 5.0 * t)) / 12.0); });
    Rig<Plugin> rig;
    rig.set (ids::speed, 30.0f);
    write ("pitchcorrector_vowel_in.wav", vowel);
    write ("pitchcorrector_vowel_out.wav", runPlugin (rig, vowel));
    const auto steps = voice (Wave::Vowel, 3.0, [] (double t) { return (t < 1.0 ? 215.0 : (t < 2.0 ? 250.0 : 190.0)); });
    Rig<Plugin> rig2;
    rig2.set (ids::speed, 0.0f);
    write ("pitchcorrector_steps_out.wav", runPlugin (rig2, steps));
}

OFX_TEST (editor_shows_a_live_pitch_trace)
{
    Rig<Plugin> rig;
    rig.set (ids::scale, (float) kMajor);
    const auto in = voice (Wave::Vowel, 5.0, [] (double t) { return 200.0 * std::pow (2.0, (0.4 + 3.0 * std::floor (t * 0.8) / 12.0 + 0.3 * std::sin (2.0 * 3.14159 * 5.5 * t) / 12.0)); });
    std::unique_ptr<juce::AudioProcessorEditor> editor (rig.proc.createEditor());
    OFX_CHECK (editor != nullptr);
    if (editor == nullptr)
        return;
    const int block = (int) (fsr() / 30.0);
    for (size_t pos = 0; pos + (size_t) block <= in.size(); pos += (size_t) block)
    {
        Signal b (in.begin() + (long) pos, in.begin() + (long) pos + block);
        rig.run (b, block);
        static_cast<PitchCorrectionEditor*> (editor.get())->update();
    }
    const auto img = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
    OFX_CHECK (img.isValid());
    const auto r = rig.proc.getReading();
    std::printf ("    live reading: detected %.2f corrected %.2f target %d\n", (double) r.detected, (double) r.corrected, r.target);
    OFX_CHECK (r.target >= 0);
    const auto dir = juce::SystemStats::getEnvironmentVariable ("OFX_SNAPSHOT_DIR", {});
    if (dir.isNotEmpty() && img.isValid())
    {
        juce::File f = juce::File (dir).getChildFile ("PitchCorrection_active_en.png");
        f.deleteFile();
        juce::FileOutputStream os (f);
        if (os.openedOk())
            juce::PNGImageFormat().writeImageToStream (img, os);
    }
}

// the host resets on transport stop: the next start must not replay audio from before (clicks)
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::pitchcorrection::PitchCorrectionProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::pitchcorrection::PitchCorrectionProcessor>(); }
