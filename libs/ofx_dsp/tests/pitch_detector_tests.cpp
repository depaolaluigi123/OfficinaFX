// Tests: PitchDetector (sine, saw, missing fundamental, glissando, noise, silence, aliasing, cost).
#include <ofx/dsp/PitchDetector.h>
#include <ofx/test/OfxTest.h>

#include <chrono>
#include <cmath>
#include <random>

using namespace ofx::dsp;
using namespace ofxtest;

namespace
{
double centsBetween (double f, double ref) { return 1200.0 * std::log2 (f / ref); }

double midiToHz (int m) { return 440.0 * std::pow (2.0, (m - 69) / 12.0); }

struct Frame
{
    double time; ///< seconds at the moment the result was ready
    PitchDetector::Result r;
    double delay; ///< analysis delay (seconds)
};

enum class Wave { Sine, Saw, MissingFundamental };

/** Band-limited periodic waveform (partials up to 8 kHz) at the instantaneous phase `phase` (cycles). */
double waveform (Wave w, double phase, double f0)
{
    const double twoPi = 2.0 * kTestPi;
    switch (w)
    {
        case Wave::Sine: return std::sin (twoPi * phase);
        case Wave::Saw:
        {
            double s = 0.0;
            for (int h = 1; h * f0 < 8000.0 && h < 200; ++h)
                s += std::sin (twoPi * h * phase) / h;
            return 0.55 * s;
        }
        default:
        {
            double s = 0.0;
            for (int h = 2; h <= 6; ++h)
                s += std::sin (twoPi * h * phase + 0.3 * h) / h;
            return 1.2 * s;
        }
    }
}

std::vector<double> makeSignal (Wave w, double f0, double seconds, double fs, double ampDb = -6.0)
{
    const int n = (int) (seconds * fs);
    std::vector<double> x ((size_t) n);
    const double amp = fromDb (ampDb);
    for (int i = 0; i < n; ++i)
        x[(size_t) i] = amp * waveform (w, f0 * i / fs, f0);
    return x;
}

std::vector<Frame> detect (const std::vector<double>& x, double fs, const PitchDetector::Config& c = {})
{
    PitchDetector d;
    d.prepare (fs, c);
    std::vector<Frame> frames;
    for (size_t i = 0; i < x.size(); ++i)
        if (d.push (x[i]))
            frames.push_back ({ (double) i / fs, d.get(), d.getAnalysisDelaySeconds() });
    return frames;
}

/** Largest |error| in cents over the frames from `fromSec`; also counts voiced frames. */
double maxErrorCents (const std::vector<Frame>& frames, double f0, double fromSec, int& unvoiced)
{
    double worst = 0.0;
    unvoiced = 0;
    for (const auto& f : frames)
    {
        if (f.time < fromSec)
            continue;
        if (! f.r.voiced)
        {
            ++unvoiced;
            continue;
        }
        worst = std::max (worst, std::abs (centsBetween (f.r.hz, f0)));
    }
    return worst;
}

void checkEverySemitone (Wave w, const char* name)
{
    const double fs = sampleRate();
    double worst = 0.0;
    int bad = 0, totalUnvoiced = 0;
    for (int m = 23; m <= 88; ++m) // B0 .. E6
    {
        const double f0 = midiToHz (m);
        const auto frames = detect (makeSignal (w, f0, 0.6, fs, -6.0 - 0.2 * (m % 7)), fs);
        int unvoiced = 0;
        const double e = maxErrorCents (frames, f0, 0.3, unvoiced);
        totalUnvoiced += unvoiced;
        worst = std::max (worst, e);
        if (e > 1.0 || unvoiced > 0)
        {
            ++bad;
            std::printf ("    %s midi %d (%.2f Hz): error %.3f cents, unvoiced %d\n", name, m, f0, e, unvoiced);
        }
    }
    std::printf ("    %s every semitone B0..E6: worst error %.4f cents, notes failing %d\n", name, worst, bad);
    OFX_CHECK (bad == 0);
    OFX_CHECK (worst <= 1.0);
    OFX_CHECK (totalUnvoiced == 0);
}
} // namespace

OFX_TEST (pitch_sine_every_semitone) { checkEverySemitone (Wave::Sine, "sine"); }
OFX_TEST (pitch_saw_every_semitone) { checkEverySemitone (Wave::Saw, "saw"); }
OFX_TEST (pitch_missing_fundamental_every_semitone) { checkEverySemitone (Wave::MissingFundamental, "harmonics 2..6"); }

OFX_TEST (pitch_sine_off_grid_frequencies)
{
    const double fs = sampleRate();
    double worst = 0.0;
    for (double f0 : { 31.3, 47.77, 83.1, 110.0, 196.4, 277.18, 523.9, 777.7, 1033.3, 1399.0 })
    {
        const auto frames = detect (makeSignal (Wave::Sine, f0, 0.8, fs), fs);
        int unvoiced = 0;
        const double e = maxErrorCents (frames, f0, 0.4, unvoiced);
        worst = std::max (worst, e);
        OFX_CHECK (unvoiced == 0);
    }
    std::printf ("    sine off-grid: worst error %.4f cents\n", worst);
    OFX_CHECK (worst <= 1.0);
}

OFX_TEST (pitch_no_octave_errors_and_glissando)
{
    const double fs = sampleRate();
    // saw glissando 100 -> 400 Hz in 4 s (exponential), phase integrated
    const double seconds = 4.0;
    const int n = (int) (seconds * fs);
    std::vector<double> x ((size_t) n);
    std::vector<double> fTrue ((size_t) n);
    double phase = 0.0;
    for (int i = 0; i < n; ++i)
    {
        const double f = 100.0 * std::pow (4.0, i / (double) n);
        fTrue[(size_t) i] = f;
        x[(size_t) i] = 0.5 * waveform (Wave::Saw, phase, f);
        phase += f / fs;
    }
    const auto frames = detect (x, fs);
    int octaveErrors = 0, counted = 0, unvoiced = 0;
    double worstCents = 0.0;
    for (const auto& f : frames)
    {
        if (f.time < 0.3)
            continue;
        ++counted;
        if (! f.r.voiced)
        {
            ++unvoiced;
            continue;
        }
        const int centreIndex = std::clamp ((int) ((f.time - f.delay) * fs), 0, n - 1);
        const double truth = fTrue[(size_t) centreIndex];
        const double c = centsBetween (f.r.hz, truth);
        worstCents = std::max (worstCents, std::abs (c));
        if (std::abs (c) > 400.0) // further than a major third from the true pitch: octave or similar error
            ++octaveErrors;
    }
    const double pct = 100.0 * octaveErrors / std::max (1, counted);
    std::printf ("    glissando: %d frames, octave errors %d (%.3f %%), unvoiced %d, worst %.1f cents\n", counted,
                 octaveErrors, pct, unvoiced, worstCents);
    OFX_CHECK (pct < 1.0);
}

OFX_TEST (pitch_noise_does_not_disturb)
{
    const double fs = sampleRate();
    std::mt19937 rng (7);
    std::uniform_real_distribution<double> uni (-1.0, 1.0);
    double worst = 0.0;
    for (int m : { 28, 40, 52, 64, 76, 88 })
    {
        const double f0 = midiToHz (m);
        for (Wave w : { Wave::Sine, Wave::Saw })
        {
            auto x = makeSignal (w, f0, 1.0, fs, -6.0);
            double e2 = 0.0;
            for (double v : x)
                e2 += v * v;
            const double rms = std::sqrt (e2 / (double) x.size());
            const double noiseRms = rms * 0.01; // -40 dB relative
            const double a = noiseRms * std::sqrt (3.0); // uniform: rms = a / sqrt (3)
            for (auto& v : x)
                v += a * uni (rng);
            const auto frames = detect (x, fs);
            int unvoiced = 0;
            const double e = maxErrorCents (frames, f0, 0.4, unvoiced);
            worst = std::max (worst, e);
            OFX_CHECK (unvoiced == 0);
        }
    }
    std::printf ("    noise at -40 dB: worst error %.4f cents\n", worst);
    OFX_CHECK (worst < 2.0);
}

OFX_TEST (pitch_white_noise_is_unvoiced)
{
    const double fs = sampleRate();
    int total = 0, voiced = 0;
    for (unsigned seed : { 1u, 2u, 3u })
    {
        std::mt19937 rng (seed);
        std::uniform_real_distribution<double> uni (-0.5, 0.5);
        std::vector<double> x ((size_t) (3.0 * fs));
        for (auto& v : x)
            v = uni (rng);
        for (const auto& f : detect (x, fs))
        {
            ++total;
            voiced += f.r.voiced ? 1 : 0;
        }
    }
    const double pct = 100.0 * voiced / std::max (1, total);
    std::printf ("    white noise: voiced %d of %d frames (%.2f %%)\n", voiced, total, pct);
    OFX_CHECK (pct < 5.0);
}

OFX_TEST (pitch_silence_and_quiet_are_unvoiced)
{
    const double fs = sampleRate();
    {
        const auto frames = detect (std::vector<double> ((size_t) fs, 0.0), fs);
        bool any = false;
        for (const auto& f : frames)
            any = any || f.r.voiced;
        OFX_CHECK (! frames.empty() && ! any);
    }
    {
        // a clean tone at -70 dBFS is below the -60 dBFS gate
        const auto frames = detect (makeSignal (Wave::Sine, 220.0, 1.0, fs, -70.0), fs);
        bool any = false;
        for (const auto& f : frames)
            any = any || f.r.voiced;
        OFX_CHECK (! any);
    }
    {
        // and at -50 dBFS it is accepted
        const auto frames = detect (makeSignal (Wave::Sine, 220.0, 1.0, fs, -50.0), fs);
        int unvoiced = 0;
        const double e = maxErrorCents (frames, 220.0, 0.4, unvoiced);
        OFX_CHECK (unvoiced == 0 && e < 1.0);
    }
    {
        std::vector<double> x (4096, 0.0);
        x[10] = std::numeric_limits<double>::quiet_NaN();
        x[20] = std::numeric_limits<double>::infinity();
        PitchDetector d;
        d.prepare (fs, {});
        bool finite = true;
        for (double v : x)
            if (d.push (v))
                finite = finite && std::isfinite (d.get().hz) && std::isfinite (d.get().clarity);
        OFX_CHECK (finite);
    }
}

OFX_TEST (pitch_high_frequencies_do_not_alias)
{
    const double fs = sampleRate();
    // tones that would fold into 100 Hz .. 3 kHz if the decimation filter were missing
    const double internal = fs / std::floor (fs / 22050.0);
    int voiced = 0;
    for (double fold : { 150.0, 440.0, 1500.0 })
    {
        const double f = internal - fold; // aliases onto `fold`
        if (f >= fs * 0.45)
            continue;
        const auto frames = detect (makeSignal (Wave::Sine, f, 0.6, fs, -6.0), fs);
        for (const auto& fr : frames)
            voiced += fr.r.voiced ? 1 : 0;
    }
    std::printf ("    alias tones: voiced frames %d\n", voiced);
    OFX_CHECK (voiced == 0);
}

OFX_TEST (pitch_detector_is_deterministic_and_resettable)
{
    const double fs = sampleRate();
    const auto x = makeSignal (Wave::Saw, 196.0, 0.5, fs);
    PitchDetector a, b;
    a.prepare (fs, {});
    b.prepare (fs, {});
    for (int rep = 0; rep < 2; ++rep)
    {
        std::vector<double> ra, rb;
        for (double v : x)
        {
            if (a.push (v))
                ra.push_back (a.get().hz);
            if (b.push (v))
                rb.push_back (b.get().hz);
        }
        OFX_CHECK (ra == rb && ! ra.empty());
        if (rep == 0)
        {
            a.reset();
            b.prepare (fs, {});
        }
    }
    OFX_CHECK (a.getAnalysisDelaySeconds() > 0.05 && a.getAnalysisDelaySeconds() < 0.1);
}

OFX_TEST (pitch_detector_cost)
{
    const double fs = sampleRate();
    const auto x = makeSignal (Wave::Saw, 110.0, 2.0, fs);
    PitchDetector d;
    d.prepare (fs, {});
    const auto t0 = std::chrono::steady_clock::now();
    int results = 0;
    for (double v : x)
        results += d.push (v) ? 1 : 0;
    const double ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count();
    std::printf ("    cost: %.1f ms for 2 s of audio (%.2f %% of one core), %d analyses\n", ms, ms / 20.0, results);
    OFX_CHECK (results > 80);
    OFX_CHECK (! ofxtest::cpuChecksEnabled() || ms < 1600.0); // generous: only catches a runaway cost
}
