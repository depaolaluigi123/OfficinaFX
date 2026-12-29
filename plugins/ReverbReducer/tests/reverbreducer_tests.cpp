// Reverb Tail Adjuster tests: shared checks plus tail reduction / enhancement on a synthetic RT60 = 1 s tail, direct sound
// preservation, null at zero settings, sustained programme preservation, listen modes and RT60 estimation.
#include <ofx/test/ProcessorTests.h>

#include <ReverbReducerIds.h>
#include <ReverbReducerProcessor.h>

#include <random>

using namespace ofx::reverbreducer;
using ofxtest::Rig;
using ofxtest::Signal;

namespace
{
using Plugin = ReverbReducerProcessor;
constexpr double kPi = ofxtest::kTestPi;

// Dry impulses (amplitude 0.5) every `period` s, each followed by an exponentially decaying noise tail
// (fixed realisation, RT60 `rt` s, initial rms 0.1): the impulse train convolved with a synthetic room response.
Signal impulseTail (int n, double period, double rt, unsigned seed = 1)
{
    const double fs = ofxtest::sampleRate();
    const int tailLen = (int) (rt * 1.2 * fs);
    std::mt19937 rng (seed);
    std::normal_distribution<double> d (0.0, 0.1);
    std::vector<double> tail ((size_t) tailLen);
    const double delta = 3.0 * std::log (10.0) / rt;
    for (int i = 0; i < tailLen; ++i)
        tail[(size_t) i] = d (rng) * std::exp (-delta * i / fs);
    Signal s ((size_t) n, 0.0f);
    for (double p = 0.2; p * fs < n; p += period)
    {
        const int pos = (int) (p * fs);
        s[(size_t) pos] += 0.5f;
        for (int i = 0; i < tailLen && pos + 1 + i < n; ++i)
            s[(size_t) (pos + 1 + i)] += (float) tail[(size_t) i];
    }
    return s;
}

// Energy (dB) of the output (compensated for latency) in [t0, t1] seconds after each impulse k = first..last.
double windowEnergyDb (const Signal& s, int latency, double period, int first, int last, double t0, double t1)
{
    const double fs = ofxtest::sampleRate();
    double e = 0.0;
    for (int k = first; k <= last; ++k)
    {
        const size_t a = (size_t) ((0.2 + k * period + t0) * fs) + (size_t) latency;
        const size_t b = std::min (s.size(), (size_t) ((0.2 + k * period + t1) * fs) + (size_t) latency);
        for (size_t i = a; i < b; ++i)
            e += (double) s[i] * s[i];
    }
    return 10.0 * std::log10 (e + 1e-30);
}

double windowEnergyDbIn (const Signal& s, double period, int first, int last, double t0, double t1)
{
    return windowEnergyDb (s, 0, period, first, last, t0, t1);
}

void allBands (Rig<Plugin>& rig, float reduce, float enhance, float gain)
{
    for (int b = 0; b < 3; ++b)
    {
        rig.set (ids::reduce[b], reduce);
        rig.set (ids::enhance[b], enhance);
        rig.set (ids::bandGain[b], gain);
    }
}
} // namespace

OFX_TEST (fuzz) { ofxtest::checkFuzz<Plugin>(); }
OFX_TEST (state) { ofxtest::checkStateRoundTrip<Plugin>(); }
OFX_TEST (mono) { ofxtest::checkMonoSwitch<Plugin>(); }
OFX_TEST (bypass) { ofxtest::checkBypass<Plugin>(); }
OFX_TEST (translations) { ofxtest::checkTranslations<Plugin>(); }
OFX_TEST (editor) { ofxtest::checkEditorRenders<Plugin>(); }
OFX_TEST (param_text) { ofxtest::checkParameterText<Plugin>(); }
OFX_TEST (presets) { ofxtest::checkPresetsProcess<Plugin>(); }

OFX_TEST (crossover_labels_are_exact)
{
    Rig<Plugin> rig;
    ofx::core::Translations::get().setLanguage (ofx::Language::English);
    OFX_CHECK (ofx::tr ("k.xoLM") == "Low/Mid" && ofx::tr ("k.xoMH") == "Mid/High");
    ofx::core::Translations::get().setLanguage (ofx::Language::Italian);
    OFX_CHECK (ofx::tr ("k.xoLM") == "Basse/Medie" && ofx::tr ("k.xoMH") == "Medie/Alte");
    ofx::core::Translations::get().setLanguage (ofx::Language::English);
}

OFX_TEST (tail_reduced_direct_kept)
{
    // Spec: reduce 100 % on all bands -> tail energy 200-800 ms after each impulse down >= 10 dB, first 10 ms
    // changed <= 2 dB. (Impulses every 1 s, RT60 1 s given to the estimator.)
    Rig<Plugin> rig;
    allBands (rig, 100.0f, 0.0f, 0.0f);
    rig.set (ids::reverbAuto, 0.0f);
    rig.set (ids::reverbTime, 1.0f);
    const int n = ofxtest::samples (8.0);
    const auto in = impulseTail (n, 1.0, 1.0);
    const auto out = rig.run (in).l;
    const int lat = rig.proc.getLatencySamples();
    const double tailDrop = windowEnergyDbIn (in, 1.0, 3, 6, 0.2, 0.8) - windowEnergyDb (out, lat, 1.0, 3, 6, 0.2, 0.8);
    const double headDrop = windowEnergyDbIn (in, 1.0, 3, 6, 0.0, 0.01) - windowEnergyDb (out, lat, 1.0, 3, 6, 0.0, 0.01);
    OFX_CHECK (tailDrop >= 10.0);
    OFX_CHECK (std::abs (headDrop) <= 2.0);
}

OFX_TEST (enhance_raises_tail)
{
    // Enhance 100 % gives the reverberant component +12 dB; the tail energy must rise by at least 4 dB (spec).
    Rig<Plugin> rig;
    allBands (rig, 0.0f, 100.0f, 0.0f);
    rig.set (ids::reverbAuto, 0.0f);
    rig.set (ids::reverbTime, 1.0f);
    const int n = ofxtest::samples (8.0);
    const auto in = impulseTail (n, 1.0, 1.0);
    const auto out = rig.run (in).l;
    const int lat = rig.proc.getLatencySamples();
    OFX_CHECK (windowEnergyDb (out, lat, 1.0, 3, 6, 0.2, 0.8) - windowEnergyDbIn (in, 1.0, 3, 6, 0.2, 0.8) >= 4.0);
}

OFX_TEST (zero_settings_is_null)
{
    Rig<Plugin> rig;
    allBands (rig, 0.0f, 0.0f, 0.0f);
    const int n = ofxtest::samples (3.0);
    const auto in = impulseTail (n, 1.0, 1.0);
    const auto out = rig.run (in).l;
    const int lat = rig.proc.getLatencySamples();
    OFX_CHECK (lat > 0);
    double err = 0.0;
    for (size_t i = 0; i + (size_t) lat < in.size(); ++i)
        err = std::max (err, (double) std::abs (out[i + (size_t) lat] - in[i]));
    OFX_CHECK (err < 1e-5);
}

OFX_TEST (sustained_programme_is_preserved)
{
    // Sustained chords whose partials change every 0.6 s (20 ms cross-fades), default settings. A stationary
    // sinusoid has constant power, so q = P / P(-T_d) = 1 and the model gives zero reverberant weight: gain 1.
    // Each partial must stay within 0.2 dB from 150 ms after a change to 100 ms before the next.
    Rig<Plugin> rig;
    const double fs = ofxtest::sampleRate();
    const int n = ofxtest::samples (3.0);
    const double chords[5][3] = { { 220, 330, 440 }, { 247, 370, 494 }, { 196, 294, 392 }, { 262, 392, 523 }, { 220, 330, 440 } };
    Signal in ((size_t) n, 0.0f);
    for (int c = 0; c < 5; ++c)
        for (int i = 0; i < n; ++i)
        {
            const double t = i / fs, a = 0.6 * c - 0.01, b = 0.6 * (c + 1) + 0.01;
            double env = 0.0;
            if (t >= a && t < b)
                env = std::min ({ 1.0, (t - a) / 0.02, (b - t) / 0.02 });
            if (env <= 0.0)
                continue;
            for (double f : chords[c])
                in[(size_t) i] += (float) (0.05 * env * std::sin (2.0 * kPi * f * t));
        }
    const auto out = rig.run (in).l;
    const int lat = rig.proc.getLatencySamples();
    for (int c = 0; c < 4; ++c)
        for (double f : chords[c])
        {
            const size_t a = (size_t) ((0.6 * c + 0.15) * fs), b = (size_t) ((0.6 * (c + 1) - 0.1) * fs);
            double re[2] = {}, im[2] = {};
            for (size_t i = a; i < b; ++i)
            {
                const double cs = std::cos (2.0 * kPi * f * (double) i / fs), sn = std::sin (2.0 * kPi * f * (double) i / fs);
                re[0] += in[i] * cs; im[0] += in[i] * sn;
                re[1] += out[i + (size_t) lat] * cs; im[1] += out[i + (size_t) lat] * sn;
            }
            const double dB = 10.0 * std::log10 ((re[1] * re[1] + im[1] * im[1]) / (re[0] * re[0] + im[0] * im[0]));
            OFX_CHECK (std::abs (dB) <= 0.2);
        }
}

OFX_TEST (listen_modes_split_the_signal)
{
    // Direct only + Reverb only = output of the all-neutral path: direct (g) + reverb (1-g) = 1.
    Rig<Plugin> a, b, c;
    for (auto* r : { &a, &b, &c })
    {
        r->set (ids::reverbAuto, 0.0f);
        r->set (ids::reverbTime, 1.0f);
    }
    b.set (ids::listen, (float) kReverbOnly);
    c.set (ids::listen, (float) kDirectOnly);
    const int n = ofxtest::samples (4.0);
    const auto in = impulseTail (n, 1.0, 1.0);
    const auto o2 = b.run (in).l, o3 = c.run (in).l;
    double err = 0.0;
    for (size_t i = 0; i < in.size(); ++i)
        err = std::max (err, (double) std::abs (o2[i] + o3[i] - (i >= (size_t) a.proc.getLatencySamples() ? in[i - (size_t) a.proc.getLatencySamples()] : 0.0f)));
    OFX_CHECK (err < 1e-4);
}

OFX_TEST (auto_reverb_time_is_estimated)
{
    // Impulses every 2 s with an RT60 = 1 s tail: the envelope falls 60 dB/s, so the line fit gives 1 s.
    // Statistical error of the fit over ~50 envelope points is a few percent: +-30 % is required.
    Rig<Plugin> rig;
    const int n = ofxtest::samples (9.0);
    rig.run (impulseTail (n, 2.0, 1.0, 5));
    const double rt = rig.proc.getRt60InUse();
    OFX_CHECK (rt >= 0.7 && rt <= 1.3);
}

OFX_TEST (latency_is_reported)
{
    Rig<Plugin> rig;
    OFX_CHECK (rig.proc.getLatencySamples() == (ofxtest::sampleRate() > 64000.0 ? 4096 : 2048));
}

// the host resets on transport stop: the next start must not replay audio from before (clicks)
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::reverbreducer::ReverbReducerProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::reverbreducer::ReverbReducerProcessor>(); }
