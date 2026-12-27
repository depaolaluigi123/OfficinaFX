// Resonant Peak Reducer tests: shared checks, then exactness at depth 0, tone against pink noise, noise left alone,
// harmonic tone, zone, Removed, mix, link, block size, CPU and the editor.
#include <ofx/test/ProcessorTests.h>

#include <ResonanceSuppressorEditor.h>
#include <ResonanceSuppressorIds.h>
#include <ResonanceSuppressorProcessor.h>

#include <algorithm>
#include <chrono>
#include <random>

using namespace ofx::resonancesuppressor;
using ofxtest::Rig;
using ofxtest::Signal;

namespace
{
using Plugin = ResonanceSuppressorProcessor;

/** Pink noise (1/f power), deterministic, with no energy below 20 Hz, at the given RMS (dB). */
Signal pink (int n, double rmsDb, unsigned seed)
{
    int size = 1, order = 0;
    while (size < n)
        size <<= 1, ++order;
    ofx::dsp::Fft fft (order);
    std::vector<ofx::dsp::Cpx> x ((size_t) size);
    std::mt19937 rng (seed);
    std::uniform_real_distribution<double> phase (0.0, 2.0 * ofxtest::kTestPi);
    const int first = std::max (1, (int) std::ceil (20.0 * size / ofxtest::sampleRate()));
    for (int k = first; k < size / 2; ++k)
    {
        const double a = 1.0 / std::sqrt ((double) k), ph = phase (rng);
        x[(size_t) k] = { a * std::cos (ph), a * std::sin (ph) };
        x[(size_t) (size - k)] = ofx::dsp::conj (x[(size_t) k]);
    }
    fft.inverse (x.data());
    Signal s ((size_t) n);
    double energy = 0.0;
    for (int i = 0; i < n; ++i)
    {
        s[(size_t) i] = (float) x[(size_t) i].re;
        energy += (double) s[(size_t) i] * s[(size_t) i];
    }
    const double gain = ofxtest::fromDb (rmsDb) / std::sqrt (energy / n);
    for (auto& v : s)
        v = (float) (v * gain);
    return s;
}

constexpr int kOrder = 14; // 16384-point analysis of the tests

/** Power spectrum (Hann, hop N/2, summed) of the part of `x` that starts at `from`. */
std::vector<double> spectrum (const Signal& x, size_t from)
{
    const int n = 1 << kOrder;
    ofx::dsp::Fft fft (kOrder);
    std::vector<double> acc ((size_t) n / 2 + 1, 0.0), w ((size_t) n);
    ofx::dsp::makeHannWindow (w.data(), n);
    std::vector<ofx::dsp::Cpx> b ((size_t) n);
    for (size_t p = from; p + (size_t) n <= x.size(); p += (size_t) n / 2)
    {
        for (int i = 0; i < n; ++i)
            b[(size_t) i] = { x[p + (size_t) i] * w[(size_t) i], 0.0 };
        fft.forward (b.data());
        for (int k = 0; k <= n / 2; ++k)
            acc[(size_t) k] += b[(size_t) k].re * b[(size_t) k].re + b[(size_t) k].im * b[(size_t) k].im;
    }
    return acc;
}

double band (const std::vector<double>& sp, double lo, double hi)
{
    double sum = 0.0;
    for (size_t k = 0; k < sp.size(); ++k)
    {
        const double f = (double) k * ofxtest::sampleRate() / (1 << kOrder);
        if (f >= lo && f < hi)
            sum += sp[k];
    }
    return sum;
}

double changeDb (const std::vector<double>& in, const std::vector<double>& out, double lo, double hi)
{
    return 10.0 * std::log10 (band (out, lo, hi) / band (in, lo, hi));
}

/** Largest change (dB) over the third-octave bands centred from 100 Hz to 16 kHz. */
double worstThirdOctave (const Signal& in, const Signal& out, size_t from)
{
    const auto a = spectrum (in, from), b = spectrum (out, from);
    double worst = 0.0;
    for (double fc = 100.0; fc < 16500.0; fc *= std::pow (2.0, 1.0 / 3.0))
    {
        const double d = changeDb (a, b, fc / std::pow (2.0, 1.0 / 6.0), fc * std::pow (2.0, 1.0 / 6.0));
        if (std::abs (d) > std::abs (worst))
            worst = d;
    }
    return worst;
}

Signal sineAmp (int n, double freq, double amp)
{
    Signal s ((size_t) n);
    for (int i = 0; i < n; ++i)
        s[(size_t) i] = (float) (amp * std::sin (2.0 * ofxtest::kTestPi * freq * i / ofxtest::sampleRate()));
    return s;
}

Signal add (Signal a, const Signal& b, double gainB = 1.0)
{
    for (size_t i = 0; i < a.size(); ++i)
        a[i] += (float) (gainB * b[i]);
    return a;
}

/** Lets the 20 ms smoothers of mix, gain and monitor reach the values just set (a block of silence). */
void settle (Rig<Plugin>& rig) { rig.run (ofxtest::silence (ofxtest::samples (0.05))); }

int expectedLatency() { return ofxtest::sampleRate() > 100000.0 ? 8192 : ofxtest::sampleRate() > 50000.0 ? 4096 : 2048; }

/** Amplitude of a sine of frequency f in x[from, to) (Hann weighted correlation). */
double toneAmplitude (const Signal& x, double f, size_t from, size_t to)
{
    double re = 0.0, im = 0.0, w = 0.0;
    const double fs = ofxtest::sampleRate();
    for (size_t i = from; i < to; ++i)
    {
        const double h = 0.5 - 0.5 * std::cos (2.0 * ofxtest::kTestPi * (double) (i - from) / (double) (to - from));
        re += h * x[i] * std::cos (2.0 * ofxtest::kTestPi * f * (double) i / fs);
        im += h * x[i] * std::sin (2.0 * ofxtest::kTestPi * f * (double) i / fs);
        w += h;
    }
    return 2.0 * std::sqrt (re * re + im * im) / w;
}

/** Energy (dB) around a tone (+-3 bins of the analysis). */
double toneBand (const std::vector<double>& sp, double f)
{
    const double bin = ofxtest::sampleRate() / (1 << kOrder);
    return 10.0 * std::log10 (band (sp, f - 3.0 * bin, f + 3.0 * bin) + 1.0e-30);
}
} // namespace

OFX_TEST (fuzz) { ofxtest::checkFuzz<Plugin>(); }
OFX_TEST (state) { ofxtest::checkStateRoundTrip<Plugin>(); }
OFX_TEST (mono) { ofxtest::checkMonoSwitch<Plugin>(); }
OFX_TEST (bypass) { ofxtest::checkBypass<Plugin>(); }
OFX_TEST (translations) { ofxtest::checkTranslations<Plugin>(); }
OFX_TEST (param_text) { ofxtest::checkParameterText<Plugin>(); }
OFX_TEST (presets) { ofxtest::checkPresetsProcess<Plugin>(); }
OFX_TEST (editor) { ofxtest::checkEditorRenders<Plugin>(); }

OFX_TEST (latency_is_the_frame)
{
    Rig<Plugin> rig;
    std::printf ("    latency %d samples (expected %d)\n", rig.proc.getLatencySamples(), expectedLatency());
    OFX_CHECK (rig.proc.getLatencySamples() == expectedLatency());
    ofxtest::checkLatencyMatchesImpulse<Plugin> ([] (Rig<Plugin>& r) { r.set (ids::depth, 0.0f); }, 0);
    // also with the effect working: the impulse is a broadband event, the peak must stay at the latency +- 1
    ofxtest::checkLatencyMatchesImpulse<Plugin> ([] (Rig<Plugin>& r) { r.set (ids::depth, 100.0f); }, 1);
}

OFX_TEST (depth_zero_is_an_exact_delay)
{
    Rig<Plugin> rig;
    rig.set (ids::depth, 0.0f);
    const auto in = pink (ofxtest::samples (3.0), -12.0, 5);
    const auto out = rig.run (in, ofxtest::noise (ofxtest::samples (3.0), 0.3f, 8), nullptr, nullptr, { 480, 1, 1000 });
    const int lat = rig.proc.getLatencySamples();
    Signal delayed (in.size(), 0.0f);
    for (size_t i = (size_t) lat; i < in.size(); ++i)
        delayed[i] = in[i - (size_t) lat];
    const double nullDb = ofxtest::nullDb (out.l, delayed);
    std::printf ("    depth 0: null against the delayed input %.1f dB\n", nullDb);
    OFX_CHECK (nullDb < -100.0);
}

OFX_TEST (tone_above_pink_noise_is_lowered)
{
    const int n = ofxtest::samples (7.0);
    const size_t from = (size_t) ofxtest::samples (4.0);
    const auto noise = pink (n, -24.0, 1);
    const double fTone = 3100.0;
    const auto unit = sineAmp (n, fTone, 0.01);
    // third-octave band of the tone: 2.76 .. 3.48 kHz; the tone is 15 dB above the noise power of that band
    const double noiseBand = band (spectrum (noise, from), 2760.0, 3480.0);
    const double toneBandPower = band (spectrum (unit, from), 2760.0, 3480.0);
    const double gain = std::sqrt (noiseBand / toneBandPower * ofxtest::fromDb (15.0) * ofxtest::fromDb (15.0));
    const auto mixed = add (noise, unit, gain);
    const auto a = spectrum (mixed, from);
    std::printf ("    tone/noise in the third octave: %.2f dB\n", 10.0 * std::log10 (gain * gain * toneBandPower / noiseBand));

    for (double depth : { 75.0, 100.0 })
    {
        Rig<Plugin> rig;
        rig.set (ids::depth, (float) depth);
        const auto out = rig.run (mixed);
        const auto b = spectrum (out.l, from);
        const double down = toneBand (b, fTone) - toneBand (a, fTone);
        std::printf ("    depth %.0f: tone %.2f dB\n", depth, down);
        if (depth == 75.0)
            OFX_CHECK (down <= -8.0);
        else
            OFX_CHECK (down <= -10.0);
    }
}

OFX_TEST (pink_noise_alone_is_left_alone)
{
    const int n = ofxtest::samples (7.0);
    const size_t from = (size_t) ofxtest::samples (3.0);
    const auto noise = pink (n, -24.0, 3), noiseR = pink (n, -24.0, 4);
    for (double depth : { 50.0, 100.0 })
    {
        Rig<Plugin> rig;
        rig.set (ids::depth, (float) depth);
        const auto out = rig.run (noise, noiseR, nullptr, nullptr, 480);
        const double worstL = worstThirdOctave (noise, out.l, from), worstR = worstThirdOctave (noiseR, out.r, from);
        std::printf ("    depth %.0f: largest change in a third octave L %.2f dB, R %.2f dB\n", depth, worstL, worstR);
        const double limit = depth == 50.0 ? 1.0 : 1.5;
        OFX_CHECK (std::abs (worstL) < limit && std::abs (worstR) < limit);
    }
}

OFX_TEST (white_noise_is_left_alone)
{
    const int n = ofxtest::samples (7.0);
    const size_t from = (size_t) ofxtest::samples (3.0);
    const auto noise = ofxtest::noise (n, 0.3f, 12);
    Rig<Plugin> rig;
    const auto out = rig.run (noise);
    const double worst = worstThirdOctave (noise, out.l, from);
    std::printf ("    white noise, default: largest change in a third octave %.2f dB\n", worst);
    OFX_CHECK (std::abs (worst) < 1.0);
}

OFX_TEST (harmonic_tone_keeps_its_level)
{
    const int n = ofxtest::samples (7.0);
    const size_t from = (size_t) ofxtest::samples (3.0);
    const double f0 = 110.0;
    Signal saw ((size_t) n);
    double ph = 0.0;
    for (auto& v : saw)
    {
        v = (float) (0.3 * (2.0 * ph - 1.0));
        ph += f0 / ofxtest::sampleRate();
        ph -= std::floor (ph);
    }
    Rig<Plugin> rig;
    const auto out = rig.run (saw);
    const auto a = spectrum (saw, from), b = spectrum (out.l, from);
    double total = 0.0, totalOut = 0.0;
    for (size_t k = 0; k < a.size(); ++k)
        total += a[k], totalOut += b[k];
    const double loss = 10.0 * std::log10 (totalOut / total);
    std::printf ("    saw 110 Hz, default: level change %.2f dB; per harmonic (dB):", loss);
    for (int h = 1; h <= 24; ++h)
        std::printf (" %d:%.2f", h, changeDb (a, b, h * f0 * 0.97, h * f0 * 1.03));
    std::printf ("\n");
    OFX_CHECK (loss > -3.0);
}

namespace
{
/** A held note: harmonics falling by 9 dB per octave up to 15 kHz, 5.5 Hz vibrato of 25 cents, a little noise. */
Signal heldNote (int n, double f0, double ringHz, double ringDb)
{
    Signal x = pink (n, -62.0, 11);
    const double fs = ofxtest::sampleRate(), pi2 = 2.0 * ofxtest::kTestPi;
    std::vector<double> amp;
    for (int h = 1; h * f0 < 15000.0; ++h)
        amp.push_back (0.15 * std::pow ((double) h, -1.5));
    if (ringHz > 0.0)
        amp[(size_t) std::lround (ringHz / f0) - 1] *= ofxtest::fromDb (ringDb);
    double ph = 0.0;
    for (int i = 0; i < n; ++i)
    {
        double v = 0.0;
        for (size_t h = 0; h < amp.size(); ++h)
            v += amp[h] * std::sin ((double) (h + 1) * ph + 0.7 * (double) (h * h));
        x[(size_t) i] += (float) v;
        ph += pi2 * f0 * std::pow (2.0, 25.0 / 1200.0 * std::sin (pi2 * 5.5 * i / fs)) / fs;
        if (ph > 1.0e4 * pi2)
            ph -= 1.0e4 * pi2;
    }
    return x;
}
} // namespace

OFX_TEST (held_notes_are_not_thinned)
{
    const int n = ofxtest::samples (5.0);
    const size_t from = (size_t) ofxtest::samples (2.0);
    for (double f0 : { 110.0, 220.0, 330.0, 440.0, 660.0, 880.0 })
    {
        const auto x = heldNote (n, f0, 0.0, 0.0);
        Rig<Plugin> rig;
        const auto out = rig.run (x);
        const auto a = spectrum (x, from), b = spectrum (out.l, from);
        double worst = 0.0;
        std::printf ("    %.0f Hz:", f0);
        for (int h = 1; h <= 10; ++h)
        {
            const double d = changeDb (a, b, h * f0 * 0.95, h * f0 * 1.05);
            worst = std::min (worst, d);
            std::printf (" %.1f", d);
        }
        std::printf ("\n");
        OFX_CHECK (worst > -3.0);
    }
}

OFX_TEST (neighbouring_rings_need_notes_off)
{
    const int n = ofxtest::samples (5.0);
    const size_t from = (size_t) ofxtest::samples (2.0);
    auto x = pink (n, -30.0, 12);
    for (double f : { 3100.0, 4150.0, 5300.0 })
        x = add (x, sineAmp (n, f, 0.03));
    double change[2] = {};
    for (int on = 0; on < 2; ++on)
    {
        Rig<Plugin> rig;
        rig.set (ids::notes, (float) on);
        rig.set (ids::depth, 100.0f);
        const auto out = rig.run (x);
        change[on] = changeDb (spectrum (x, from), spectrum (out.l, from), 4100.0, 4200.0);
    }
    std::printf ("    three rings side by side: notes off %.1f dB, on %.1f dB\n", change[0], change[1]);
    OFX_CHECK (change[0] < -5.0);
    OFX_CHECK (change[1] > -2.0);
}

OFX_TEST (a_ringing_harmonic_is_lowered)
{
    const int n = ofxtest::samples (5.0);
    const size_t from = (size_t) ofxtest::samples (2.0);
    for (double f0 : { 220.0, 440.0 })
    {
        const double ring = 3080.0;
        const auto x = heldNote (n, f0, ring, 18.0);
        Rig<Plugin> rig;
        rig.set (ids::depth, 75.0f);
        const auto out = rig.run (x);
        const auto a = spectrum (x, from), b = spectrum (out.l, from);
        const double d = changeDb (a, b, ring * 0.95, ring * 1.05);
        std::printf ("    %.0f Hz, harmonic at 3080 Hz raised by 18 dB: %.1f dB\n", f0, d);
        OFX_CHECK (d < -5.0);
    }
}

OFX_TEST (outside_the_zone_is_untouched)
{
    const int n = ofxtest::samples (6.0);
    const size_t from = (size_t) ofxtest::samples (3.0);
    const double inside = 2000.0;
    auto x = pink (n, -30.0, 6);
    x = add (x, sineAmp (n, inside, 0.05));
    x = add (x, sineAmp (n, 440.0, 0.05));
    x = add (x, sineAmp (n, 900.0, 0.05));  // just under the low limit
    x = add (x, sineAmp (n, 3500.0, 0.05)); // just over the high limit
    x = add (x, sineAmp (n, 8000.0, 0.05));
    Rig<Plugin> rig;
    rig.set (ids::depth, 100.0f);
    rig.set (ids::selectivity, 0.0f);
    rig.set (ids::notes, 0.0f); // five tones at once: they would count as the partials of a note
    rig.set (ids::lowFreq, 1000.0f);
    rig.set (ids::highFreq, 3200.0f);
    const auto out = rig.run (x);
    const auto a = spectrum (x, from), b = spectrum (out.l, from);
    const double zone = toneBand (b, inside) - toneBand (a, inside);
    double worst = 0.0;
    for (double f : { 440.0, 900.0, 3500.0, 8000.0 })
        worst = std::max (worst, std::abs (toneBand (b, f) - toneBand (a, f)));
    const double lowNoise = changeDb (a, b, 150.0, 700.0), highNoise = changeDb (a, b, 4000.0, 7000.0);
    std::printf ("    zone 1000..3200 Hz: tone inside %.2f dB; tones outside change at most %.4f dB; noise outside %.4f / %.4f dB\n",
                 zone, worst, lowNoise, highNoise);
    OFX_CHECK (zone < -3.0);
    OFX_CHECK (worst < 0.2);
    OFX_CHECK (std::abs (lowNoise) < 0.2 && std::abs (highNoise) < 0.2);
}

OFX_TEST (upside_down_zone_is_harmless)
{
    const int n = ofxtest::samples (5.0);
    const size_t from = (size_t) ofxtest::samples (2.5);
    const auto x = add (pink (n, -30.0, 7), sineAmp (n, 1500.0, 0.05));
    Rig<Plugin> rig;
    rig.set (ids::depth, 100.0f);
    rig.set (ids::lowFreq, 2000.0f);
    rig.set (ids::highFreq, 1000.0f);
    const auto out = rig.run (x);
    OFX_CHECK (ofxtest::isBounded (out.l, 8.0f));
    const auto a = spectrum (x, from), b = spectrum (out.l, from);
    const double d = toneBand (b, 1500.0) - toneBand (a, 1500.0);
    std::printf ("    low 2000 Hz above high 1000 Hz: tone at 1500 Hz changes %.3f dB\n", d);
    OFX_CHECK (std::abs (d) < 0.2);
}

OFX_TEST (result_plus_removed_is_the_delayed_input)
{
    const int n = ofxtest::samples (4.0);
    const auto in = add (pink (n, -20.0, 9), sineAmp (n, 3100.0, 0.1));
    for (double mix : { 100.0, 60.0 })
    {
        Rig<Plugin> a, b;
        for (auto* r : { &a, &b })
        {
            r->set (ids::depth, 100.0f);
            r->set (ids::mix, (float) mix);
        }
        b.set (ids::monitor, 1.0f);
        settle (a);
        settle (b);
        const auto result = a.run (in), removed = b.run (in);
        const int lat = a.proc.getLatencySamples();
        double worst = 0.0, removedPeak = 0.0;
        for (size_t i = 0; i < in.size(); ++i)
        {
            const float delayed = i >= (size_t) lat ? in[i - (size_t) lat] : 0.0f;
            worst = std::max (worst, (double) std::abs (result.l[i] + removed.l[i] - delayed));
            removedPeak = std::max (removedPeak, (double) std::abs (removed.l[i]));
        }
        std::printf ("    mix %.0f: largest |result + removed - delayed input| %.2e, removed peak %.4f\n", mix, worst, removedPeak);
        OFX_CHECK (worst < 1.0e-6);
        OFX_CHECK (removedPeak > 0.001);
    }
}

OFX_TEST (mix_blends_dry_and_wet)
{
    const int n = ofxtest::samples (3.0);
    const auto in = add (pink (n, -20.0, 10), sineAmp (n, 3100.0, 0.1));
    Rig<Plugin> dry, half, full;
    for (auto* r : { &dry, &half, &full })
        r->set (ids::depth, 100.0f);
    dry.set (ids::mix, 0.0f);
    half.set (ids::mix, 50.0f);
    for (auto* r : { &dry, &half, &full })
        settle (*r);
    const auto d = dry.run (in), h = half.run (in), f = full.run (in);
    const int lat = dry.proc.getLatencySamples();
    double toDelayed = 0.0, toMean = 0.0;
    for (size_t i = 0; i < in.size(); ++i)
    {
        const float delayed = i >= (size_t) lat ? in[i - (size_t) lat] : 0.0f;
        toDelayed = std::max (toDelayed, (double) std::abs (d.l[i] - delayed));
        toMean = std::max (toMean, (double) std::abs (h.l[i] - 0.5f * (d.l[i] + f.l[i])));
    }
    std::printf ("    mix 0 against the delayed input %.2e, mix 50 against the mean %.2e\n", toDelayed, toMean);
    OFX_CHECK (toDelayed <= ofxtest::kSampleTolerance);
    OFX_CHECK (toMean < 1.0e-6);
}

OFX_TEST (output_gain_scales)
{
    const int n = ofxtest::samples (2.0);
    const auto in = pink (n, -20.0, 11);
    Rig<Plugin> a, b;
    b.set (ids::outGain, 6.0f);
    const auto x = a.run (in), y = b.run (in);
    const double ratio = ofxtest::rmsDb (y.l, (size_t) ofxtest::samples (1.0)) - ofxtest::rmsDb (x.l, (size_t) ofxtest::samples (1.0));
    std::printf ("    output gain +6 dB: measured %.3f dB\n", ratio);
    OFX_CHECK_NEAR (ratio, 6.0, 0.05);
}

OFX_TEST (monitor_switch_does_not_click)
{
    const int n = ofxtest::samples (3.0);
    const auto in = add (pink (n, -30.0, 13), sineAmp (n, 3100.0, 0.2));
    Rig<Plugin> rig;
    rig.set (ids::depth, 100.0f);
    Signal out;
    const int half = n / 2;
    const Signal first (in.begin(), in.begin() + half), second (in.begin() + half, in.end());
    const auto a = rig.run (first);
    rig.set (ids::monitor, 1.0f);
    const auto b = rig.run (second);
    out = a.l;
    out.insert (out.end(), b.l.begin(), b.l.end());
    double step = 0.0, typical = 0.0;
    for (size_t i = 1; i < out.size(); ++i)
    {
        const double d = std::abs (out[i] - out[i - 1]);
        if (i >= (size_t) half - 200 && i < (size_t) half + 2000)
            step = std::max (step, d);
        else if (i > (size_t) ofxtest::samples (1.0))
            typical = std::max (typical, d);
    }
    std::printf ("    largest sample step around the switch %.4f, elsewhere %.4f\n", step, typical);
    OFX_CHECK (step <= 1.5 * typical);
}

OFX_TEST (block_size_does_not_matter)
{
    const int n = ofxtest::samples (2.0);
    const auto in = add (pink (n, -20.0, 14), sineAmp (n, 3100.0, 0.1));
    Rig<Plugin> a, b;
    for (auto* r : { &a, &b })
        r->set (ids::depth, 80.0f);
    const auto x = a.run (in, in, nullptr, nullptr, std::vector<int> { 480 });
    const auto y = b.run (in, in, nullptr, nullptr, std::vector<int> { 1, 64, 333, 4096, 17, 1024, 2 });
    double worst = 0.0;
    for (size_t i = 0; i < in.size(); ++i)
        worst = std::max (worst, (double) std::abs (x.l[i] - y.l[i]));
    std::printf ("    largest difference between block sizes %.2e\n", worst);
    OFX_CHECK (worst < 1.0e-6);
}

OFX_TEST (link_follows_the_other_channel)
{
    const int n = ofxtest::samples (7.0);
    const size_t from = (size_t) ofxtest::samples (4.0);
    const auto noiseL = pink (n, -24.0, 20), noiseR = pink (n, -24.0, 21);
    const auto left = add (noiseL, sineAmp (n, 3100.0, 0.08)); // the resonance is only in the left channel
    const auto a = spectrum (noiseR, from);
    double right[2], leftDown[2];
    const float links[2] = { 0.0f, 100.0f };
    for (int i = 0; i < 2; ++i)
    {
        Rig<Plugin> rig;
        rig.set (ids::depth, 100.0f);
        rig.set (ids::link, links[i]);
        const auto out = rig.run (left, noiseR, nullptr, nullptr, 480);
        right[i] = changeDb (a, spectrum (out.r, from), 3000.0, 3200.0);
        leftDown[i] = toneBand (spectrum (out.l, from), 3100.0) - toneBand (spectrum (left, from), 3100.0);
    }
    std::printf ("    right channel around 3.1 kHz: link 0 %.2f dB, link 100 %.2f dB; left tone %.2f / %.2f dB\n", right[0], right[1],
                 leftDown[0], leftDown[1]);
    OFX_CHECK (right[0] > -0.5);
    OFX_CHECK (right[1] < -3.0);
    OFX_CHECK (leftDown[0] < -8.0 && leftDown[1] < -8.0);
}

OFX_TEST (attack_is_faster_with_a_short_time)
{
    const int n = ofxtest::samples (1.6);
    const int onset = ofxtest::samples (0.8);
    auto noise = pink (n, -30.0, 30);
    auto tone = sineAmp (n, 3100.0, 0.08);
    for (int i = 0; i < onset; ++i)
        tone[(size_t) i] = 0.0f;
    const auto x = add (noise, tone);
    double level[2];
    const float attacks[2] = { 1.0f, 200.0f };
    for (int i = 0; i < 2; ++i)
    {
        Rig<Plugin> rig;
        rig.set (ids::depth, 100.0f);
        rig.set (ids::attack, attacks[i]);
        const auto out = rig.run (x);
        // the tone arrives at the output `latency` samples later; look at the 60 ms that start 30 ms after it
        const size_t from = (size_t) (onset + rig.proc.getLatencySamples() + ofxtest::samples (0.03));
        level[i] = ofxtest::toDb (toneAmplitude (out.l, 3100.0, from, from + (size_t) ofxtest::samples (0.06)));
    }
    std::printf ("    tone level just after the onset: attack 1 ms %.2f dB, attack 200 ms %.2f dB (input -21.9 dB)\n", level[0], level[1]);
    OFX_CHECK (level[0] < level[1] - 2.0);
}

OFX_TEST (cpu_stereo)
{
    if (ofxtest::skipCpuCheck())
        return;
    const double fs = 44100.0;
    Rig<Plugin> rig (false, 4096, fs);
    const int n = (int) (10.0 * fs);
    // a noisy input: the rig runs at 44.1 kHz whatever the rate of this run is
    Signal in ((size_t) n);
    std::mt19937 rng (3);
    std::normal_distribution<float> d (0.0f, 0.1f);
    for (auto& v : in)
        v = d (rng);
    double best = 1.0e9;
    for (int run = 0; run < 3; ++run)
    {
        const auto t0 = std::chrono::steady_clock::now();
        rig.run (in, in, nullptr, nullptr, 512);
        best = std::min (best, std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count());
    }
    const double percent = 100.0 * best / 10.0;
    std::printf ("    CPU: %.2f %% of one core (stereo, 44.1 kHz, best of 3)\n", percent);
    OFX_CHECK (percent < 25.0);
}

OFX_TEST (editor_shows_the_curves_and_moves_the_limits)
{
    Rig<Plugin> rig;
    rig.set (ids::depth, 100.0f);
    std::unique_ptr<juce::AudioProcessorEditor> base (rig.proc.createEditor());
    auto* editor = dynamic_cast<ResonanceSuppressorEditor*> (base.get());
    OFX_CHECK (editor != nullptr);
    if (editor == nullptr)
        return;
    const auto before = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
    const int n = ofxtest::samples (0.5);
    const auto x = add (pink (n, -30.0, 40), sineAmp (n, 3100.0, 0.08));
    for (int i = 0; i < 12; ++i)
    {
        rig.run (x);
        editor->refresh();
    }
    const auto after = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
    int different = 0;
    for (int y = 0; y < before.getHeight(); y += 3)
        for (int xx = 0; xx < before.getWidth(); xx += 3)
            different += before.getPixelAt (xx, y) != after.getPixelAt (xx, y) ? 1 : 0;
    std::printf ("    pixels that changed once audio runs: %d\n", different);
    OFX_CHECK (different > 500);

    const auto dir = juce::SystemStats::getEnvironmentVariable ("OFX_SNAPSHOT_DIR", {});
    if (dir.isNotEmpty())
    {
        auto& t = ofx::core::Translations::get();
        for (auto language : { ofx::Language::English, ofx::Language::Italian })
        {
            t.setLanguage (language, false);
            const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
            juce::File file = juce::File (dir).getChildFile (juce::String ("ResonanceSuppressor_active") + (language == ofx::Language::Italian ? "_it.png" : "_en.png"));
            file.deleteFile();
            juce::FileOutputStream stream (file);
            if (stream.openedOk())
                juce::PNGImageFormat().writeImageToStream (image, stream);
        }
        t.setLanguage (ofx::Language::English, false);
    }

    // the limits: mapping, hit test, drag, never crossing
    auto& sp = editor->getSpectrum();
    OFX_CHECK_NEAR (sp.xToFrequency (sp.frequencyToX (1000.0)), 1000.0, 1.0);
    OFX_CHECK (sp.markerAt (sp.frequencyToX (rig.get (ids::lowFreq))) == 1);
    OFX_CHECK (sp.markerAt (sp.frequencyToX (rig.get (ids::highFreq))) == 2);
    OFX_CHECK (sp.markerAt (sp.frequencyToX (2000.0)) == 0);
    sp.setMarker (1, 500.0);
    OFX_CHECK_NEAR (rig.get (ids::lowFreq), 500.0, 1.0);
    sp.setMarker (2, 5000.0);
    OFX_CHECK_NEAR (rig.get (ids::highFreq), 5000.0, 5.0);
    sp.setMarker (1, 1900.0);
    sp.setMarker (2, 1000.0);
    OFX_CHECK (rig.get (ids::highFreq) >= 1.18f * rig.get (ids::lowFreq));
    sp.setMarker (2, 20000.0);
    sp.setMarker (1, 19000.0);
    OFX_CHECK (rig.get (ids::lowFreq) <= 2000.0f);
}

// the host resets on transport stop: the next start must not replay audio from before (clicks)
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::resonancesuppressor::ResonanceSuppressorProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::resonancesuppressor::ResonanceSuppressorProcessor>(); }
