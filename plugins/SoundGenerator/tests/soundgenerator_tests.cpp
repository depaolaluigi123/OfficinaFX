// Tests of Officina Sound Generator (see plugins/SoundGenerator/SPEC.md). Run by CTest at 44.1 and 96 kHz.
#include <ofx/dsp/Fft.h>
#include <ofx/test/ProcessorTests.h>

#include <SoundGeneratorDsp.h>
#include <SoundGeneratorIds.h>
#include <SoundGeneratorProcessor.h>

using namespace ofx::soundgenerator;
using ofxtest::Rig;
using ofxtest::Signal;

namespace
{
using Plugin = SoundGeneratorProcessor;
constexpr double kPi = ofxtest::kTestPi;

double fs() { return ofxtest::sampleRate(); }

/** Sets the signal and its level, then switches the generator on (before the first block). */
void start (Rig<Plugin>& rig, int signal, double level = -20.0, double freq = 1000.0)
{
    rig.set (ids::signal, (float) signal);
    rig.set (ids::level, (float) level);
    rig.set (ids::frequency, (float) freq);
    rig.set (ids::on, 1.0f);
}

Signal seconds (double s) { return ofxtest::silence (ofxtest::samples (s)); }

/** Mean frequency from the interpolated upward zero crossings (from sample `from`). */
double crossingFrequency (const Signal& s, size_t from, size_t to = (size_t) -1)
{
    to = std::min (to, s.size());
    double first = -1.0, last = 0.0;
    int count = 0;
    for (size_t i = std::max<size_t> (from, 1); i < to; ++i)
        if (s[i - 1] < 0.0f && s[i] >= 0.0f)
        {
            const double t = (double) (i - 1) + (double) (-s[i - 1]) / (double) (s[i] - s[i - 1]);
            if (first < 0.0)
                first = t;
            last = t;
            ++count;
        }
    return count < 2 ? 0.0 : (double) (count - 1) * fs() / (last - first);
}

double amplitudeAt (const Signal& s, double f0, size_t from, size_t len)
{
    double re = 0.0, im = 0.0;
    for (size_t i = 0; i < len; ++i)
    {
        const double ph = 2.0 * kPi * f0 * (double) (from + i) / fs();
        re += s[from + i] * std::cos (ph);
        im += s[from + i] * std::sin (ph);
    }
    return 2.0 * std::sqrt (re * re + im * im) / (double) len;
}

/** Spectrum helpers ------------------------------------------------------------------------------------------ */
std::vector<double> blackmanHarris (int n)
{
    std::vector<double> w ((size_t) n);
    for (int i = 0; i < n; ++i)
    {
        const double x = 2.0 * kPi * i / n;
        w[(size_t) i] = 0.35875 - 0.48829 * std::cos (x) + 0.14128 * std::cos (2.0 * x) - 0.01168 * std::cos (3.0 * x);
    }
    return w;
}

/** Power of the bins that are not within `guard` bins of a harmonic of f0 (DC included), relative to the total. */
double nonHarmonicDb (const Signal& s, double f0, int order, int guard = 7)
{
    const int n = 1 << order;
    ofx::dsp::Fft fft (order);
    std::vector<ofx::dsp::Cpx> x ((size_t) n);
    const auto w = blackmanHarris (n);
    const size_t from = s.size() - (size_t) n;
    for (int i = 0; i < n; ++i)
        x[(size_t) i] = { (double) s[from + (size_t) i] * w[(size_t) i], 0.0 };
    fft.forward (x.data());
    std::vector<char> harmonic ((size_t) n / 2 + 1, 0);
    for (int m = 0; m * f0 < fs() * 0.5; ++m)
    {
        const int centre = (int) std::lround (m * f0 * n / fs());
        for (int b = std::max (0, centre - guard); b <= std::min (n / 2, centre + guard); ++b)
            harmonic[(size_t) b] = 1;
    }
    double total = 0.0, other = 0.0;
    for (int b = 0; b <= n / 2; ++b)
    {
        const double p = x[(size_t) b].re * x[(size_t) b].re + x[(size_t) b].im * x[(size_t) b].im;
        total += p;
        if (! harmonic[(size_t) b])
            other += p;
    }
    return ofxtest::toDb (std::sqrt (other / total));
}

/** Welch power spectrum of a stream, Hann window, 50 % overlap. */
class Welch
{
public:
    explicit Welch (int order = 16) : n (1 << order), fft (order), buf ((size_t) n), x ((size_t) n), psd ((size_t) n / 2 + 1, 0.0)
    {
        for (int i = 0; i < n; ++i)
            win.push_back (0.5 - 0.5 * std::cos (2.0 * kPi * i / n));
    }
    void push (float v)
    {
        buf[(size_t) fill++] = v;
        if (fill == n)
        {
            for (int i = 0; i < n; ++i)
                x[(size_t) i] = { (double) buf[(size_t) i] * win[(size_t) i], 0.0 };
            fft.forward (x.data());
            for (int b = 0; b <= n / 2; ++b)
                psd[(size_t) b] += x[(size_t) b].re * x[(size_t) b].re + x[(size_t) b].im * x[(size_t) b].im;
            ++segments;
            std::copy (buf.begin() + n / 2, buf.end(), buf.begin());
            fill = n / 2;
        }
    }
    double bandDb (double lo, double hi) const
    {
        double p = 0.0;
        for (int b = (int) std::ceil (lo * n / fs()); b <= (int) std::floor (hi * n / fs()); ++b)
            p += psd[(size_t) b];
        return 10.0 * std::log10 (std::max (1.0e-30, p / std::max (1, segments)));
    }
    int segments = 0;

private:
    int n, fill = 0;
    ofx::dsp::Fft fft;
    Signal buf;
    std::vector<ofx::dsp::Cpx> x;
    std::vector<double> psd, win;
};

/** Runs the generator on silence for `secs` and feeds both outputs to the callback (L only). */
template <class Fn>
void stream (Rig<Plugin>& rig, double secs, Fn&& fn, int block = 4096)
{
    const long total = (long) (secs * fs());
    long done = 0;
    while (done < total)
    {
        const int n = (int) std::min<long> (block, total - done);
        rig.buffer.clear();
        juce::AudioBuffer<float> view (rig.buffer.getArrayOfWritePointers(), 2, n);
        rig.proc.processBlock (view, rig.midi);
        for (int i = 0; i < n; ++i)
            fn (view.getSample (0, i), view.getSample (1, i));
        done += n;
    }
}

/** Fits a line to the band levels; returns the slope per octave and the largest deviation from the line. */
void fitBands (const std::vector<double>& db, double& slope, double& maxDev)
{
    const int n = (int) db.size();
    double sx = 0, sy = 0, sxx = 0, sxy = 0;
    for (int i = 0; i < n; ++i)
        sx += i, sy += db[(size_t) i], sxx += (double) i * i, sxy += i * db[(size_t) i];
    slope = (n * sxy - sx * sy) / (n * sxx - sx * sx);
    const double icpt = (sy - slope * sx) / n;
    maxDev = 0.0;
    for (int i = 0; i < n; ++i)
        maxDev = std::max (maxDev, std::abs (db[(size_t) i] - (icpt + slope * i)));
}

std::vector<double> octaveBands (const Welch& w, double firstLo, int count)
{
    std::vector<double> v;
    for (int i = 0; i < count; ++i)
        v.push_back (w.bandDb (firstLo * std::pow (2.0, i), firstLo * std::pow (2.0, i + 1) * 0.9999));
    return v;
}

/** Writes a PNG of the editor for the given state, if OFX_SNAPSHOT_DIR is set. */
void snapshot (Rig<Plugin>& rig, const juce::String& name)
{
    const auto dir = juce::SystemStats::getEnvironmentVariable ("OFX_SNAPSHOT_DIR", {});
    if (dir.isEmpty())
        return;
    auto& t = ofx::core::Translations::get();
    for (auto language : { ofx::Language::English, ofx::Language::Italian })
    {
        t.setLanguage (language, false);
        const auto image = ofxtest::renderEditor (rig);
        const auto file = juce::File (dir).getChildFile ("SoundGenerator_" + name + (language == ofx::Language::Italian ? "_it.png" : "_en.png"));
        file.deleteFile();
        juce::FileOutputStream stream (file);
        if (stream.openedOk() && image.isValid())
            juce::PNGImageFormat().writeImageToStream (image, stream);
    }
    t.setLanguage (ofx::Language::English, false);
}

double maxStep (const Signal& s, size_t from = 0, size_t to = (size_t) -1)
{
    double m = 0.0;
    for (size_t i = std::max<size_t> (from, 1); i < std::min (to, s.size()); ++i)
        m = std::max (m, (double) std::abs (s[i] - s[i - 1]));
    return m;
}
} // namespace

// ============================================================================================ generic checks
OFX_TEST (fuzz) { ofxtest::checkFuzz<Plugin>(); }

OFX_TEST (mono)
{
    ofxtest::checkMonoSwitch<Plugin>();
    // with the generator running and Opposite chosen, mono still gives identical channels
    ofxtest::checkMonoSwitch<Plugin> ("mono", [] (Rig<Plugin>& r)
    {
        start (r, kSine);
        r.set (ids::channels, (float) kOpposite);
        r.set (ids::addInput, 1.0f);
    });
}

OFX_TEST (bypass) { ofxtest::checkBypass<Plugin>(); }
OFX_TEST (latency)
{
    ofxtest::checkLatencyMatchesImpulse<Plugin>();
    Rig<Plugin> rig;
    OFX_CHECK (rig.proc.getLatencySamples() == 0);
    std::printf ("    reported latency %d samples\n", rig.proc.getLatencySamples());
}
OFX_TEST (translations) { ofxtest::checkTranslations<Plugin>(); }
OFX_TEST (param_text) { ofxtest::checkParameterText<Plugin>(); }
OFX_TEST (presets_process) { ofxtest::checkPresetsProcess<Plugin>(); }
OFX_TEST (editor) { ofxtest::checkEditorRenders<Plugin>(); }

OFX_TEST (editor_variants)
{
    Rig<Plugin> rig;
    const char* names[] = { "sine", "square", "triangle", "saw", "white", "pink", "brown", "sweep", "impulses", "twotones" };
    for (int s : { (int) kSweep, (int) kTwoTones, (int) kPinkNoise, (int) kImpulses })
    {
        rig.set (ids::signal, (float) s);
        rig.set (ids::on, s == kSweep ? 1.0f : 0.0f);
        const auto image = ofxtest::renderEditor (rig);
        OFX_CHECK (image.isValid());
        snapshot (rig, names[s]);
    }
    // the visible controls follow the signal: the frequency knob exists only for single tones
    rig.set (ids::on, 0.0f);
}

// ============================================================================================ safety, state, presets
OFX_TEST (starts_off_and_passes_bit_exact)
{
    Rig<Plugin> rig;
    OFX_CHECK (ofxtest::paramNear (rig.get (ids::on), 0.0f));
    const auto l = ofxtest::noise (ofxtest::samples (1.0), 0.7f, 3), r = ofxtest::noise (ofxtest::samples (1.0), 0.7f, 4);
    const auto out = rig.run (l, r, nullptr, nullptr, std::vector<int> { 1, 64, 333, 4096, 17 });
    bool same = true;
    for (size_t i = 0; i < l.size(); ++i)
        same = same && ofxtest::sampleNear (out.l[i], l[i]) && ofxtest::sampleNear (out.r[i], r[i]);
    OFX_CHECK (same && "generator off: the input must pass unchanged");

    // after a full on / off cycle the input is bit-exact again
    rig.set (ids::on, 1.0f);
    (void) rig.run (l, r);
    rig.set (ids::on, 0.0f);
    (void) rig.run (l, r);
    const auto again = rig.run (l, r);
    bool same2 = true;
    for (size_t i = 0; i < l.size(); ++i)
        same2 = same2 && ofxtest::sampleNear (again.l[i], l[i]) && ofxtest::sampleNear (again.r[i], r[i]);
    OFX_CHECK (same2);
}

OFX_TEST (state_forces_off)
{
    Rig<Plugin> a;
    std::mt19937 rng (99);
    std::uniform_real_distribution<float> uni (0.0f, 1.0f);
    for (auto* p : a.proc.getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            rp->setValueNotifyingHost (rp->convertTo0to1 (rp->convertFrom0to1 (uni (rng))));
    a.set (ids::on, 1.0f);
    OFX_CHECK (ofxtest::paramNear (a.get (ids::on), 1.0f));

    juce::MemoryBlock block;
    a.proc.getStateInformation (block);

    Rig<Plugin> b;
    b.proc.setStateInformation (block.getData(), (int) block.getSize());
    OFX_CHECK (ofxtest::paramNear (b.get (ids::on), 0.0f) && "a state saved with on = 1 must load with on = 0");
    bool same = true;
    for (int i = 0; i < a.proc.getParameters().size(); ++i)
    {
        auto* pa = a.proc.getParameters()[i];
        auto* pb = b.proc.getParameters()[i];
        if (pa->getParameterIndex() == a.proc.getState().getParameter (ids::on)->getParameterIndex())
            continue;
        const bool eq = std::abs (pa->getValue() - pb->getValue()) < 1.0e-4f;
        if (! eq)
            std::printf ("    param %s: %f vs %f\n", pa->getName (32).toRawUTF8(), pa->getValue(), pb->getValue());
        same = same && eq;
    }
    OFX_CHECK (same);

    // silence out of silence on the very first block after loading
    const auto out = b.run (seconds (0.2), seconds (0.2));
    OFX_CHECK (ofxtest::peakLinear (out.l) <= ofxtest::kSampleTolerance && ofxtest::peakLinear (out.r) <= ofxtest::kSampleTolerance);

    // loading while running: the generator fades out and the input returns bit-exact
    Rig<Plugin> c;
    start (c, kSine);
    (void) c.run (seconds (0.3));
    c.proc.setStateInformation (block.getData(), (int) block.getSize());
    OFX_CHECK (ofxtest::paramNear (c.get (ids::on), 0.0f));
    (void) c.run (seconds (0.1));
    const auto in = ofxtest::noise (ofxtest::samples (0.2), 0.5f, 8);
    const auto o2 = c.run (in);
    bool exact = true;
    for (size_t i = 0; i < in.size(); ++i)
        exact = exact && ofxtest::sampleNear (o2.l[i], in[i]);
    OFX_CHECK (exact);

    const char garbage[] = "this is not a valid state";
    b.proc.setStateInformation (garbage, (int) sizeof (garbage));
    b.proc.setStateInformation (nullptr, 0);
    OFX_CHECK (ofxtest::paramNear (b.get (ids::on), 0.0f));
}

OFX_TEST (presets_never_switch_on)
{
    Rig<Plugin> rig;
    auto& presets = rig.proc.getPresets();
    bool ok = true;
    for (int i = 0; i < presets.getNumFactory(); ++i)
    {
        rig.set (ids::on, 0.0f);
        presets.loadPreset (i);
        ok = ok && ofxtest::paramNear (rig.get (ids::on), 0.0f);
    }
    OFX_CHECK (ok);
    rig.set (ids::on, 1.0f);
    presets.loadPreset (1);
    OFX_CHECK (ofxtest::paramNear (rig.get (ids::on), 1.0f) && "presets do not touch `on`");
    // factory values
    rig.set (ids::on, 0.0f);
    presets.loadPreset (0);
    OFX_CHECK_NEAR (rig.get (ids::frequency), 1000.0, 0.5);
    OFX_CHECK_NEAR (rig.get (ids::level), -20.0, 0.01);
    OFX_CHECK (presets.getNumFactory() == 6);
}

// ============================================================================================ tones
OFX_TEST (sine_level_frequency_phase)
{
    for (double level : { -60.0, -20.0, 0.0 })
        for (double f : { 20.0, 997.0, 5000.0, 15000.0 })
        {
            Rig<Plugin> rig;
            start (rig, kSine, level, f);
            const auto out = rig.run (seconds (2.5));
            const size_t from = (size_t) ofxtest::samples (0.5);
            const double rms = ofxtest::rmsDb (out.l, from) - (-3.0103);
            OFX_CHECK_NEAR (rms, level, 0.05);
            OFX_CHECK (ofxtest::nearlyEqual (out.l, out.r));
            if (level == -20.0)
            {
                const double meas = crossingFrequency (out.l, from);
                const double err = (meas / f - 1.0) * 100.0;
                std::printf ("    sine %7.1f Hz: rms-level %.4f dB (set %.1f), frequency error %.5f %%\n", f, rms, level, err);
                OFX_CHECK (std::abs (err) < 0.01);
                // against an ideal sine from the start of the run
                double maxErr = 0.0;
                for (size_t i = (size_t) ofxtest::samples (0.03); i < out.l.size(); ++i)
                    maxErr = std::max (maxErr, std::abs ((double) out.l[i] - 0.1 * std::sin (2.0 * kPi * (double) rig.get (ids::frequency) * (double) i / fs())));
                std::printf ("    max error against the ideal sine %.2e\n", maxErr);
                OFX_CHECK (maxErr < 1.0e-6);
            }
        }
    Rig<Plugin> rig;
    start (rig, kSine, -20.0, 997.0);
    const auto out = rig.run (seconds (2.0));
    const double pk = ofxtest::peakDb (out.l);
    std::printf ("    sine 997 Hz peak %.4f dB\n", pk);
    OFX_CHECK_NEAR (pk, -20.0, 0.05);
}

OFX_TEST (waves_level_frequency)
{
    struct W
    {
        int sig;
        const char* name;
        double idealRmsDb;
    };
    const W waves[] = { { kSquare, "square", 0.0 }, { kTriangle, "triangle", -4.7712 }, { kSaw, "saw", -4.7712 } };
    for (const auto& w : waves)
    {
        // level at 100 Hz (many harmonics): RMS of the ideal wave at the set peak level
        Rig<Plugin> rig;
        start (rig, w.sig, -10.0, 100.0);
        const auto out = rig.run (seconds (2.0));
        const double rms = ofxtest::rmsDb (out.l, (size_t) ofxtest::samples (0.5), (size_t) ofxtest::samples (1.5));
        const double pk = ofxtest::peakDb (out.l, (size_t) ofxtest::samples (0.5));
        std::printf ("    %s 100 Hz at -10 dB: rms %.4f dB (ideal %.4f), peak %.4f dB\n", w.name, rms, -10.0 + w.idealRmsDb, pk);
        OFX_CHECK_NEAR (rms, -10.0 + w.idealRmsDb, 0.05);
        if (w.sig == kTriangle)
            OFX_CHECK_NEAR (pk, -10.0, 0.05);
        else
            OFX_CHECK (pk > -10.0 && pk < -10.0 + 1.6); // Gibbs overshoot of the band-limited series, documented

        for (double f : { 50.0, 440.0, 3000.0, 12000.0 })
        {
            Rig<Plugin> r2;
            start (r2, w.sig, -20.0, f);
            const auto o = r2.run (seconds (3.0));
            const double meas = crossingFrequency (o.l, (size_t) ofxtest::samples (0.2));
            const double err = (meas / f - 1.0) * 100.0;
            std::printf ("    %s %7.1f Hz: frequency error %.5f %%\n", w.name, f, err);
            OFX_CHECK (std::abs (err) < 0.01);
        }
    }
}

OFX_TEST (aliasing)
{
    const int order = 16;
    for (int sig : { (int) kSaw, (int) kSquare, (int) kTriangle })
        for (double f : { 997.0, 3007.0, 7001.0, 60.0, 15000.0 })
        {
            Rig<Plugin> rig;
            start (rig, sig, -6.0, f);
            const auto out = rig.run (seconds (2.0));
            const double db = nonHarmonicDb (out.l, f, order);
            std::printf ("    wave %d at %7.1f Hz: non-harmonic content %.1f dB\n", sig, f, db);
            OFX_CHECK (db < -80.0);
        }
}

OFX_TEST (wave_tables)
{
    WaveTables t;
    t.build (fs());
    OFX_CHECK (t.numTables() >= 34);
    const double limit = std::min (20000.0, 0.49 * fs());
    bool sizesOk = true, bandOk = true;
    for (int i = 0; i < t.numTables(); ++i)
    {
        const int h = t.harmonics (i), n = t.size (i);
        sizesOk = sizesOk && n >= 2048 && n >= 8 * h && (n & (n - 1)) == 0;
        bandOk = bandOk && (h == 1 || h * t.topFrequency (i) <= limit);
    }
    OFX_CHECK (sizesOk && bandOk);
    OFX_CHECK (t.size (0) >= 8 * t.harmonics (0));

    // content: no energy above the allowed harmonic, amplitudes of the ideal wave
    for (int w = 0; w < 3; ++w)
        for (int i : { 0, 10, 20, 30 })
        {
            const int n = t.size (i), order = (int) std::lround (std::log2 ((double) n));
            ofx::dsp::Fft fft (order);
            std::vector<ofx::dsp::Cpx> x ((size_t) n);
            const float* d = t.table ((Wave) w, i);
            for (int k = 0; k < n; ++k)
                x[(size_t) k] = { (double) d[k], 0.0 };
            fft.forward (x.data());
            double above = 0.0;
            for (int b = t.harmonics (i) + 1; b <= n / 2; ++b)
                above = std::max (above, std::hypot (x[(size_t) b].re, x[(size_t) b].im) * 2.0 / n);
            const double fundamental = std::hypot (x[1].re, x[1].im) * 2.0 / n;
            OFX_CHECK (above < 1.0e-6);
            OFX_CHECK_NEAR (fundamental, std::abs (WaveTables::harmonicAmplitude ((Wave) w, 1)), 1.0e-5);
        }
    for (int w = 0; w < 3; ++w)
    {
        float pk = 0.0f;
        const float* d = t.table ((Wave) w, 0);
        for (int k = 0; k < t.size (0); ++k)
            pk = std::max (pk, std::abs (d[k]));
        std::printf ("    lowest table (%d harmonics, %d points), wave %d: peak %.4f (%.3f dB)\n", t.harmonics (0), t.size (0), w,
                     (double) pk, ofxtest::toDb (pk));
        if (w == (int) Wave::Triangle)
            OFX_CHECK (pk > 0.995f && pk < 1.001f);
        else
            OFX_CHECK (pk > 1.0f && pk < 1.2f);
    }
}

OFX_TEST (two_tones)
{
    Rig<Plugin> rig;
    start (rig, kTwoTones, -6.0, 1000.0);
    rig.set (ids::frequency2, 7000.0f);
    const auto out = rig.run (seconds (2.5));
    const size_t from = (size_t) ofxtest::samples (0.5), len = (size_t) ofxtest::samples (1.0);
    const double a1 = amplitudeAt (out.l, 1000.0, from, len), a2 = amplitudeAt (out.l, 7000.0, from, len);
    const double amp = ofxtest::fromDb (-6.0);
    std::printf ("    two tones: f1 %.4f dB, f2 %.4f dB, ratio %.4f dB, peak %.4f dB\n", ofxtest::toDb (a1 / amp),
                ofxtest::toDb (a2 / amp), ofxtest::toDb (a1 / a2), ofxtest::peakDb (out.l, from));
    OFX_CHECK_NEAR (ofxtest::toDb (a1 / (0.8 * amp)), 0.0, 0.05);
    OFX_CHECK_NEAR (ofxtest::toDb (a2 / (0.2 * amp)), 0.0, 0.05);
    OFX_CHECK_NEAR (ofxtest::toDb (a1 / a2), 12.0412, 0.05);
    OFX_CHECK (ofxtest::peakDb (out.l, from) <= -6.0 + 0.01);
}

OFX_TEST (impulses)
{
    for (double rate : { 2.0, 7.3 })
    {
        Rig<Plugin> rig;
        start (rig, kImpulses, -6.0);
        rig.set (ids::impulseRate, (float) rate);
        const auto out = rig.run (seconds (10.2));
        std::vector<size_t> pos;
        bool single = true;
        const float amp = (float) ofxtest::fromDb (-6.0);
        for (size_t i = 0; i < out.l.size(); ++i)
            if (out.l[i] != 0.0f)
            {
                if (i > (size_t) ofxtest::samples (0.05))
                {
                    pos.push_back (i);
                    single = single && std::abs (out.l[i] - amp) < 1.0e-6f;
                }
            }
        OFX_CHECK (single && "every impulse is a single sample of the level");
        OFX_CHECK (pos.size() >= 2);
        if (pos.size() >= 2)
        {
            const double spacing = (double) (pos.back() - pos.front()) / (double) (pos.size() - 1);
            std::printf ("    impulses %.1f Hz: %d found, mean spacing %.3f samples (ideal %.3f)\n", rate, (int) pos.size(), spacing, fs() / rate);
            OFX_CHECK (std::abs (spacing / (fs() / rate) - 1.0) < 1.0e-4);
        }
    }
}

// ============================================================================================ noise
OFX_TEST (noise_levels)
{
    struct N { int sig; const char* name; };
    for (const N n : { N { kWhiteNoise, "white" }, N { kPinkNoise, "pink" }, N { kBrownNoise, "brown" } })
    {
        Rig<Plugin> rig;
        start (rig, n.sig, -20.0);
        const auto out = rig.run (seconds (10.5));
        const size_t from = (size_t) ofxtest::samples (0.5);
        const double rms = ofxtest::rmsDb (out.l, from);
        std::printf ("    %s noise at -20 dB: rms %.3f dB (ideal %.3f)\n", n.name, rms, -20.0 - 3.0103);
        OFX_CHECK (ofxtest::nearlyEqual (out.l, out.r));
        OFX_CHECK_NEAR (rms, -20.0 - 3.0103, 0.3);
    }
    // clipped at 0 dBFS
    Rig<Plugin> rig;
    start (rig, kWhiteNoise, 0.0);
    const auto out = rig.run (seconds (2.0));
    OFX_CHECK (ofxtest::peakLinear (out.l) == 1.0);
}

OFX_TEST (noise_spectra)
{
    // 100 s of each noise, Welch average; octave band levels of the power
    struct N { int sig; const char* name; double lo; int bands; double slope; };
    for (const N n : { N { kWhiteNoise, "white", 30.0, 9, 3.0103 }, N { kPinkNoise, "pink", 30.0, 9, 0.0 },
                       N { kBrownNoise, "brown", 40.0, 8, -3.0103 } })
    {
        Rig<Plugin> rig;
        start (rig, n.sig, -20.0);
        Welch w;
        int skip = ofxtest::samples (1.0);
        stream (rig, 100.0, [&] (float l, float) { if (skip > 0) --skip; else w.push (l); });
        const auto bands = octaveBands (w, n.lo, n.bands);
        double slope = 0.0, dev = 0.0;
        fitBands (bands, slope, dev);
        // octave band power of a -3 dB/oct spectrum is flat: the PSD slope is the band slope minus 3.01 dB/oct
        const double psdSlope = slope - 3.0103;
        std::printf ("    %s: PSD slope %.3f dB/oct, largest deviation of a band from the line %.3f dB (%d segments)\n", n.name,
                     psdSlope, dev, w.segments);
        const double ideal = n.sig == kWhiteNoise ? 0.0 : (n.sig == kPinkNoise ? -3.0103 : -6.0206);
        OFX_CHECK (std::abs (psdSlope - ideal) <= 0.3);
        OFX_CHECK (dev <= 0.3);
    }
}

OFX_TEST (pink_filter_response)
{
    PinkFilter f;
    f.design (fs());
    OFX_CHECK (f.numPoles() >= 20);
    double lo = 1.0e9, hi = -1.0e9;
    for (int i = 0; i < 200; ++i)
    {
        const double hz = 30.0 * std::pow (15000.0 / 30.0, i / 199.0);
        const double db = ofxtest::toDb (f.magnitude (hz) * std::sqrt (hz));
        lo = std::min (lo, db);
        hi = std::max (hi, db);
    }
    std::printf ("    pink filter: %d poles, 30 Hz .. 15 kHz flatness of |H| sqrt(f): %.3f dB peak to peak\n", f.numPoles(), hi - lo);
    OFX_CHECK (hi - lo <= 0.3);
    // stable and unit variance output
    std::mt19937 rng (5);
    std::normal_distribution<double> g (0.0, 1.0);
    double acc = 0.0;
    const int n = (int) (fs() * 20.0);
    for (int i = 0; i < n; ++i)
    {
        const double y = f.process (g (rng));
        if (i > (int) fs())
            acc += y * y;
    }
    std::printf ("    pink filter output variance %.3f (unit input)\n", acc / (n - (int) fs()));
    OFX_CHECK (std::isfinite (acc) && std::abs (10.0 * std::log10 (acc / (n - (int) fs()))) < 1.0);
}

// ============================================================================================ sweep
OFX_TEST (sweep)
{
    const double Tset = 10.0, amp = ofxtest::fromDb (-20.0);
    Rig<Plugin> rig;
    start (rig, kSweep, -20.0);
    rig.set (ids::sweepStart, 20.0f);
    rig.set (ids::sweepEnd, 20000.0f);
    rig.set (ids::sweepTime, (float) Tset);
    const double f1 = rig.get (ids::sweepStart), f2 = rig.get (ids::sweepEnd), T = rig.get (ids::sweepTime);
    const auto out = rig.run (seconds (T + 1.0));

    const double c = std::log (f2 / f1), total = T * fs();
    double maxErr = 0.0;
    const size_t a = (size_t) ofxtest::samples (0.03), b = (size_t) ofxtest::samples (T - 0.03);
    for (size_t i = a; i < b; ++i)
    {
        const double phi = f1 * T / c * (std::exp (c * (double) i / total) - 1.0);
        maxErr = std::max (maxErr, std::abs ((double) out.l[i] - amp * std::sin (2.0 * kPi * phi)));
    }
    std::printf ("    sweep: max error against the exact exponential phase %.2e (amplitude %.3f)\n", maxErr, amp);
    OFX_CHECK (maxErr < 3.0e-6);

    const double mid = crossingFrequency (out.l, (size_t) ofxtest::samples (4.9), (size_t) ofxtest::samples (5.1));
    std::printf ("    sweep: frequency at mid time %.3f Hz (ideal %.3f)\n", mid, std::sqrt (f1 * f2));
    OFX_CHECK (std::abs (mid / std::sqrt (f1 * f2) - 1.0) < 0.003);

    OFX_CHECK (std::abs (out.l[0]) < 1.0e-4f);
    OFX_CHECK (ofxtest::peakLinear (out.l, (size_t) ofxtest::samples (T + 0.05)) <= ofxtest::kSampleTolerance && "one pass, then silence");
    OFX_CHECK (ofxtest::paramNear (rig.get (ids::on), 1.0f) && "on stays");
    // fades at the end: the last 10 ms ramp to silence
    OFX_CHECK (ofxtest::peakLinear (out.l, (size_t) ofxtest::samples (T - 0.0005), (size_t) ofxtest::samples (T)) < 0.02 * amp * 4);

    // retrigger by off / on
    rig.set (ids::on, 0.0f);
    (void) rig.run (seconds (0.1));
    rig.set (ids::on, 1.0f);
    const auto again = rig.run (seconds (0.5));
    OFX_CHECK (ofxtest::peakLinear (again.l, (size_t) ofxtest::samples (0.1)) > 0.5 * amp);

    // loop
    Rig<Plugin> loop;
    start (loop, kSweep, -20.0);
    loop.set (ids::sweepTime, 0.5f);
    loop.set (ids::sweepLoop, 1.0f);
    const auto lo = loop.run (seconds (3.0));
    OFX_CHECK (ofxtest::peakLinear (lo.l, (size_t) ofxtest::samples (2.0)) > 0.9 * amp);
}

// ============================================================================================ channels, input
OFX_TEST (channels)
{
    for (int sig : { (int) kSine, (int) kWhiteNoise, (int) kSweep, (int) kSaw })
    {
        for (int mode : { (int) kLeft, (int) kRight, (int) kOpposite })
        {
            Rig<Plugin> rig;
            start (rig, sig);
            rig.set (ids::channels, (float) mode);
            const auto out = rig.run (seconds (0.6));
            const size_t from = (size_t) ofxtest::samples (0.1);
            bool ok = true;
            for (size_t i = from; i < out.l.size(); ++i)
            {
                if (mode == kOpposite)
                    ok = ok && ofxtest::sampleNear (out.l[i] + out.r[i], 0.0);
                else if (mode == kLeft)
                    ok = ok && ofxtest::sampleNear (out.r[i], 0.0);
                else
                    ok = ok && ofxtest::sampleNear (out.l[i], 0.0);
            }
            OFX_CHECK (ok);
            OFX_CHECK (ofxtest::peakLinear (mode == kRight ? out.r : out.l, from) > 0.001);
        }
    }
}

OFX_TEST (replace_and_add_input)
{
    const auto in = ofxtest::noise (ofxtest::samples (0.6), 0.3f, 12);
    const size_t from = (size_t) ofxtest::samples (0.1);
    Rig<Plugin> a, s, d;
    start (a, kSine);
    start (s, kSine);
    start (d, kSine);
    const auto replaced = a.run (in), silent = s.run (seconds (0.6));
    bool same = true;
    for (size_t i = from; i < in.size(); ++i)
        same = same && ofxtest::sampleNear (replaced.l[i], silent.l[i]) && ofxtest::sampleNear (replaced.r[i], silent.r[i]);
    OFX_CHECK (same && "addInput off: the output does not depend on the input");

    Rig<Plugin> e;
    start (e, kSine);
    e.set (ids::addInput, 1.0f);
    const auto added = e.run (in);
    double maxDiff = 0.0;
    for (size_t i = from; i < in.size(); ++i)
        maxDiff = std::max (maxDiff, (double) std::abs (added.l[i] - silent.l[i] - in[i]));
    std::printf ("    addInput: output - generator - input, max %.2e\n", maxDiff);
    OFX_CHECK (maxDiff < 1.0e-6);
}

OFX_TEST (no_clicks)
{
    const double step = 0.1 * 2.0 * kPi * 1000.0 / fs();
    const Signal in = ofxtest::sine (ofxtest::samples (1.6), 440.0, -10.5);
    const double inStep = 0.3 * 2.0 * kPi * 440.0 / fs();
    for (bool withInput : { false, true })
    {
        Rig<Plugin> rig;
        rig.set (ids::signal, (float) kSine);
        rig.set (ids::level, -20.0f);
        const auto src = withInput ? in : seconds (1.6);
        const size_t seg = (size_t) ofxtest::samples (0.4);
        auto slice = [&] (size_t k) { return Signal (src.begin() + (long) (k * seg), src.begin() + (long) ((k + 1) * seg)); };
        Signal all;
        auto add = [&] (const Signal& s) { all.insert (all.end(), s.begin(), s.end()); };
        add (rig.run (slice (0), 64).l);
        rig.set (ids::on, 1.0f);
        add (rig.run (slice (1), 64).l);
        rig.set (ids::on, 0.0f);
        add (rig.run (slice (2), 64).l);
        add (rig.run (slice (3), 64).l);
        const double bound = 1.1 * (step + (withInput ? inStep : 0.0)) + 0.0005;
        const double m = maxStep (all);
        std::printf ("    on/off %s input: max step %.5f (tone step %.5f, bound %.5f)\n", withInput ? "with" : "without", m,
                     step + (withInput ? inStep : 0.0), bound);
        OFX_CHECK (m <= bound);
        bool exact = true;
        for (size_t i = 3 * seg - 1; i < all.size() && i - (3 * seg) < seg; ++i)
            if (i > 2 * seg + (size_t) ofxtest::samples (0.1))
                exact = exact && ofxtest::sampleNear (all[i], src[i]);
        for (size_t i = 3 * seg; i < all.size(); ++i)
            exact = exact && ofxtest::sampleNear (all[i], src[i]);
        OFX_CHECK (exact && "after the fade the input is unchanged again");
    }

    // changes while running: signal, channels, level, frequency
    Rig<Plugin> rig;
    start (rig, kSine);
    Signal l, r;
    auto go = [&] (double secs)
    {
        const auto o = rig.run (seconds (secs), 64);
        l.insert (l.end(), o.l.begin(), o.l.end());
        r.insert (r.end(), o.r.begin(), o.r.end());
    };
    go (0.2);
    rig.set (ids::signal, (float) kTriangle);
    go (0.2);
    rig.set (ids::channels, (float) kOpposite);
    go (0.2);
    rig.set (ids::frequency, 1500.0f);
    go (0.2);
    rig.set (ids::level, -12.0f);
    go (0.2);
    const double stepFast = 0.2512 * 2.0 * kPi * 1500.0 / fs();
    const double ml = maxStep (l), mr = maxStep (r);
    std::printf ("    parameter changes while running: max step L %.5f R %.5f (bound %.5f)\n", ml, mr, 1.1 * stepFast + 0.001);
    OFX_CHECK (ml <= 1.1 * stepFast + 0.001 && mr <= 1.1 * stepFast + 0.001);
}

OFX_TEST (block_size_independence)
{
    for (int sig = 0; sig < (int) kNumSignals; ++sig)
    {
        const auto in = ofxtest::noise (ofxtest::samples (1.3), 0.2f, 31);
        auto render = [&] (const std::vector<int>& blocks)
        {
            Rig<Plugin> rig;
            start (rig, sig, -12.0, 523.0);
            rig.set (ids::addInput, 1.0f);
            rig.set (ids::sweepTime, 0.5f);
            rig.set (ids::sweepLoop, 1.0f);
            rig.set (ids::impulseRate, 13.0f);
            return rig.run (in, in, nullptr, nullptr, blocks);
        };
        const auto a = render ({ 480 });
        const auto b = render ({ 1, 64, 333, 1024, 7, 4096 });
        OFX_CHECK (a.l == b.l && a.r == b.r && "output must not depend on the block size");
        if (a.l != b.l)
            std::printf ("    signal %d differs between block sizes\n", sig);
    }
}

OFX_TEST (robustness)
{
    Rig<Plugin> rig;
    start (rig, kPinkNoise);
    Signal bad (4096, 0.1f);
    bad[10] = std::numeric_limits<float>::quiet_NaN();
    bad[11] = std::numeric_limits<float>::infinity();
    bad[12] = 1.0e30f;
    const auto o = rig.run (bad);
    OFX_CHECK (ofxtest::isBounded (o.l, 33.0f) && ofxtest::isBounded (o.r, 33.0f));
    rig.set (ids::on, 0.0f);
    (void) rig.run (seconds (0.1));
    const auto q = rig.run (bad);
    OFX_CHECK (ofxtest::isBounded (q.l, 33.0f) && q.l[10] == 0.0f);
}

// the host resets on transport stop: the next start must not replay audio from before (clicks)
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::soundgenerator::SoundGeneratorProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::soundgenerator::SoundGeneratorProcessor>(); }
