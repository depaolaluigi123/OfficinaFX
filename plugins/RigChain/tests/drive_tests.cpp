// OfficinaFX Rig Chain - measurements of the four later drive pedals. GPLv3.
#include <ofx/test/OfxTest.h>

#include <Pedal.h>

#include <ofx/dsp/Fft.h>
#include <ofx/dsp/Lfo.h>
#include <ofx/dsp/SvfFilter.h>

#include <array>
#include <chrono>
#include <initializer_list>
#include <random>
#include <vector>

using namespace ofx::rigchain;
using ofxtest::Signal;

namespace
{
using Knobs = std::array<float, kMaxKnobs>;

double fs() { return ofxtest::sampleRate(); }
int samples (double s) { return ofxtest::samples (s); }
double toDb (double v) { return ofxtest::toDb (std::max (v, 1.0e-12)); }

/** Default knobs with {knob, real value} changes (step index for step knobs). */
Knobs with (int type, std::initializer_list<std::pair<int, float>> changes = {})
{
    Knobs k {};
    for (int i = 0; i < kMaxKnobs; ++i)
        k[(size_t) i] = pedalInfo (type).knobs[i].def;
    for (const auto& c : changes)
        k[(size_t) c.first] = knobPosition (pedalInfo (type).knobs[c.first], c.second);
    return k;
}

Signal run (int type, const Knobs& k, const Signal& in)
{
    auto pedal = createPedal (type);
    pedal->prepare (fs(), 128);
    Signal l = in, r = in;
    for (size_t i = 0; i < in.size(); i += 128)
    {
        pedal->setKnobs (k.data(), {});
        pedal->process (l.data() + i, r.data() + i, (int) std::min<size_t> (128, in.size() - i));
    }
    return l;
}

Signal sine (double seconds, double hz, double peakDb) { return ofxtest::sine (samples (seconds), hz, peakDb); }

Signal noise (double seconds, double rmsDb, unsigned seed = 5)
{
    std::mt19937 rng (seed);
    ofxtest::PortableGauss g (0.0, ofxtest::fromDb (rmsDb));
    Signal s ((size_t) samples (seconds));
    for (auto& x : s)
        x = (float) g (rng);
    return s;
}

double rms (const Signal& s, double from = 0.3, double to = 1.0e9)
{
    double e = 0.0;
    const int a = samples (from), b = (int) std::min ((double) s.size(), to * fs());
    for (int i = a; i < b; ++i)
        e += (double) s[(size_t) i] * s[(size_t) i];
    return std::sqrt (e / std::max (1, b - a));
}

/** Power spectrum averaged over half overlapping Blackman-Harris windows, from 0.3 s on. */
std::vector<double> spectrum (const Signal& s, int order)
{
    const int n = 1 << order;
    ofx::dsp::Fft fft (order);
    std::vector<ofx::dsp::Cpx> x ((size_t) n);
    std::vector<double> power ((size_t) n / 2, 0.0);
    int windows = 0;
    for (int from = samples (0.3); from + n <= (int) s.size(); from += n / 2, ++windows)
    {
        for (int i = 0; i < n; ++i)
        {
            const double a = 2.0 * ofxtest::kTestPi * i / n;
            x[(size_t) i] = { (double) s[(size_t) (from + i)]
                                  * (0.35875 - 0.48829 * std::cos (a) + 0.14128 * std::cos (2 * a) - 0.01168 * std::cos (3 * a)),
                              0.0 };
        }
        fft.forward (x.data());
        for (size_t i = 0; i < power.size(); ++i)
            power[i] += x[i].re * x[i].re + x[i].im * x[i].im;
    }
    for (auto& p : power)
        p /= std::max (1, windows);
    return power;
}

/** Gain in dB of the band of the given width in octaves around `hz`, on noise. */
struct Response
{
    std::vector<double> in, out;
    Response (const Signal& a, const Signal& b) : in (spectrum (a, 13)), out (spectrum (b, 13)) {}
    double db (double hz, double octaves = 1.0 / 3.0) const
    {
        const double bin = fs() / (2.0 * in.size()), half = std::pow (2.0, octaves / 2.0);
        double i = 0.0, o = 0.0;
        for (size_t n = (size_t) (hz / half / bin); n < in.size() && n * bin <= hz * half; ++n)
        {
            i += in[n];
            o += out[n];
        }
        return 10.0 * std::log10 ((o + 1.0e-30) / (i + 1.0e-30));
    }
};

Response response (int type, const Knobs& k, double level = -20.0)
{
    const auto in = noise (3.0, level);
    return { in, run (type, k, in) };
}

/** Amplitude at `hz`, Hann windowed, after 0.3 s. */
double amp (const Signal& s, double hz)
{
    double re = 0.0, im = 0.0, norm = 0.0;
    const int from = samples (0.3), n = (int) s.size() - from;
    for (int i = 0; i < n; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos (2.0 * ofxtest::kTestPi * i / n), a = 2.0 * ofxtest::kTestPi * hz * i / fs();
        re += w * s[(size_t) (from + i)] * std::cos (a);
        im += w * s[(size_t) (from + i)] * std::sin (a);
        norm += w;
    }
    return 2.0 * std::sqrt (re * re + im * im) / norm;
}

/** Total harmonic distortion in per cent of a 220 Hz sine. */
double thd (int type, const Knobs& k, double peakDb = -20.0)
{
    const auto out = run (type, k, sine (1.3, 220.0, peakDb));
    double sum = 0.0;
    for (int n = 2; n <= 20; ++n)
        sum += std::pow (amp (out, 220.0 * n), 2);
    return 100.0 * std::sqrt (sum) / amp (out, 220.0);
}

/** Loudness of the pedal against its input for a guitar like signal: a note and some noise, -20 dBFS. */
double loudness (int type, const Knobs& k)
{
    auto in = sine (1.5, 220.0, -20.0);
    const auto extra = noise (1.5, -30.0);
    for (size_t i = 0; i < in.size(); ++i)
        in[i] += extra[i];
    return toDb (rms (run (type, k, in)) / rms (in));
}

/** Worst line that is no harmonic of a 1.3 kHz sine, against the strongest one, up to 20 kHz. */
double alias (int type, const Knobs& k)
{
    const auto p = spectrum (run (type, k, sine (1.8, 1300.0, -12.0)), 15);
    const double bin = fs() / (2.0 * p.size());
    double top = 0.0, worst = 0.0;
    for (size_t i = 8; i < p.size() && i * bin < 20000.0; ++i)
    {
        top = std::max (top, p[i]);
        if (std::abs (i * bin - 1300.0 * std::round (i * bin / 1300.0)) > 7.0 * bin)
            worst = std::max (worst, p[i]);
    }
    return 10.0 * std::log10 (worst / top + 1.0e-30);
}
} // namespace

OFX_TEST (clear_drive_adds_harmonics_around_a_clean_signal)
{
    const double t0 = thd (ClearDrive, with (ClearDrive, { { 0, 0.0f } })), t5 = thd (ClearDrive, with (ClearDrive, { { 0, 5.0f } })),
                 t10 = thd (ClearDrive, with (ClearDrive, { { 0, 10.0f } }));
    std::printf ("    THD at gain 0 / 5 / 10: clear drive %.2f / %.2f / %.2f %%, overdrive - / %.1f / %.1f %%\n", t0, t5, t10,
                 thd (Overdrive, with (Overdrive, { { 0, 5.0f } })), thd (Overdrive, with (Overdrive, { { 0, 10.0f } })));
    OFX_CHECK (t0 < 1.5 && t5 > 3.0 && t5 < 10.0 && t10 < 25.0 && t10 > t5);

    for (float gain : { 0.0f, 5.0f, 10.0f })
        for (double level : { -20.0, -70.0 })
        {
            double lo = 100.0, hi = -100.0;
            for (double hz = 80.0; hz <= 5000.0; hz *= std::pow (5000.0 / 80.0, 1.0 / 14.0))
            {
                const auto in = sine (0.8, hz, level);
                const double g = toDb (amp (run (ClearDrive, with (ClearDrive, { { 0, gain } }), in), hz) / amp (in, hz));
                lo = std::min (lo, g);
                hi = std::max (hi, g);
            }
            std::printf ("    gain %2.0f, sine at %.0f dBFS: 80 Hz .. 5 kHz %.1f .. %.1f dB (spread %.1f)\n", gain, level, lo, hi, hi - lo);
            OFX_CHECK (hi - lo < 5.0);
        }
    for (float gain : { 0.0f, 3.5f, 5.0f, 7.5f, 10.0f })
    {
        const double l = loudness (ClearDrive, with (ClearDrive, { { 0, gain } }));
        std::printf ("    loudness at gain %4.1f: %+.1f dB\n", gain, l);
        OFX_CHECK (std::abs (l) < 3.0);
    }
    const auto k = with (ClearDrive, { { 0, 5.0f } });
    const double up = toDb (rms (run (ClearDrive, k, sine (1.0, 220.0, 0.0))) / rms (run (ClearDrive, k, sine (1.0, 220.0, -20.0))));
    auto two = sine (1.0, 82.0, -20.0);
    const auto other = sine (1.0, 1000.0, -20.0);
    for (size_t i = 0; i < two.size(); ++i)
        two[i] += other[i];
    const double low = toDb (amp (run (ClearDrive, k, two), 82.0) / amp (two, 82.0));
    const auto dark = response (ClearDrive, with (ClearDrive, { { 1, 0.0f } })), flat = response (ClearDrive, with (ClearDrive)),
               bright = response (ClearDrive, with (ClearDrive, { { 1, 10.0f } }));
    std::printf ("    input +20 dB gives %.1f dB; 82 Hz beside 1 kHz %+.1f dB; treble 0 / 10 at 4 kHz %+.1f / %+.1f dB\n",
                 up, low, dark.db (4000.0) - flat.db (4000.0), bright.db (4000.0) - flat.db (4000.0));
    OFX_CHECK (up >= 10.0 && std::abs (low) < 2.0);
    OFX_CHECK (bright.db (4000.0) - dark.db (4000.0) > 12.0);
}

OFX_TEST (raw_drive_tone_and_voices)
{
    for (float voice : { 0.0f, 1.0f })
        for (float tone : { 0.0f, 5.0f, 10.0f })
        {
            const auto r = response (RawDrive, with (RawDrive, { { 1, tone }, { 2, voice } }));
            const double centre = tone == 0.0f ? 500.0 : tone == 5.0f ? 1200.0 : 3800.0;
            double peak = -200.0, at = 0.0;
            for (double hz = 200.0; hz < 9000.0; hz *= std::pow (2.0, 1.0 / 12.0))
                if (r.db (hz) > peak)
                {
                    peak = r.db (hz);
                    at = hz;
                }
            const double bass = peak - r.db (100.0), above = peak - r.db (std::min (0.4 * fs(), 4.0 * centre));
            std::printf ("    %s tone %2.0f: peak %5.0f Hz, %.1f dB over 100 Hz, %.1f dB over two octaves up\n",
                         voice == 0.0f ? "warm  " : "bright", tone, at, bass, above);
            OFX_CHECK (bass >= 8.0 && above >= 6.0 && at > centre / 1.6 && at < centre * 1.6);
        }
    const auto warm = response (RawDrive, with (RawDrive)), bright = response (RawDrive, with (RawDrive, { { 2, 1.0f } }));
    const double more = bright.db (3162.0, 1.32) - warm.db (3162.0, 1.32); // 2 .. 5 kHz
    const double difference = loudness (RawDrive, with (RawDrive, { { 2, 1.0f } })) - loudness (RawDrive, with (RawDrive));
    std::printf ("    bright over warm: %+.1f dB in 2 .. 5 kHz, %+.1f dB in loudness\n", more, difference);
    OFX_CHECK (more >= 2.0 && more <= 5.0 && std::abs (difference) < 1.5);

    const double t[3] = { thd (RawDrive, with (RawDrive, { { 0, 0.0f } })), thd (RawDrive, with (RawDrive, { { 0, 5.0f } })),
                          thd (RawDrive, with (RawDrive, { { 0, 10.0f } })) };
    std::printf ("    THD at drive 0 / 5 / 10: %.1f / %.1f / %.1f %%\n", t[0], t[1], t[2]);
    OFX_CHECK (t[0] < t[1] && t[1] < t[2]);
    for (float voice : { 0.0f, 1.0f })
    {
        std::printf ("    loudness %s, tone 0 / 2.5 / 5 / 7.5 / 10:", voice == 0.0f ? "warm" : "bright");
        for (float tone : { 0.0f, 2.5f, 5.0f, 7.5f, 10.0f })
        {
            const double l = loudness (RawDrive, with (RawDrive, { { 1, tone }, { 2, voice } }));
            std::printf (" %+.1f", l);
            OFX_CHECK (std::abs (l) < 3.0);
        }
        std::printf (" dB\n");
        const double a = alias (RawDrive, with (RawDrive, { { 0, 10.0f }, { 2, voice } }));
        std::printf ("    aliasing at 1.3 kHz, drive 10: %.1f dB\n", a);
        OFX_CHECK (a < -60.0);
    }
}

OFX_TEST (raw_distortion_leans_on_its_focus)
{
    for (float focus : { 300.0f, 600.0f, 1100.0f, 2000.0f, 4000.0f })
    {
        const auto r = response (RawDist, with (RawDist, { { 1, focus }, { 2, 100.0f } }));
        const double bass = r.db (focus) - r.db (100.0), above = r.db (focus) - r.db (std::min (0.45 * fs(), focus * 5.66));
        std::printf ("    focus %4.0f Hz, amount 100: %5.1f dB over 100 Hz, %5.1f dB over 2.5 octaves up\n", focus, bass, above);
        if (focus >= 600.0f)
            OFX_CHECK (bass >= 12.0);
        OFX_CHECK (above >= 8.0);
    }
    const auto open = response (RawDist, with (RawDist, { { 2, 0.0f } })), full = response (Distortion, with (Distortion));
    double worst = 0.0;
    for (double hz = 100.0; hz <= 5000.0; hz *= std::pow (2.0, 1.0 / 3.0))
        worst = std::max (worst, std::abs ((open.db (hz) - open.db (1000.0)) - (full.db (hz) - full.db (1000.0))));
    std::printf ("    amount 0 against the distortion, 100 Hz .. 5 kHz: within %.1f dB\n", worst);
    std::printf ("    distortion at its defaults, dB re 1 kHz:");
    for (double hz : { 80.0, 125.0, 250.0, 500.0, 1000.0, 2000.0, 4000.0, 5000.0 })
        std::printf (" %g:%+.1f", hz, full.db (hz) - full.db (1000.0));
    std::printf ("\n");
    OFX_CHECK (worst < 3.0);

    double lo = 100.0, hi = -100.0;
    for (float focus : { 300.0f, 600.0f, 1100.0f, 2000.0f, 4000.0f })
        for (float amount : { 0.0f, 35.0f, 70.0f, 100.0f })
        {
            const double l = loudness (RawDist, with (RawDist, { { 1, focus }, { 2, amount } }));
            lo = std::min (lo, l);
            hi = std::max (hi, l);
        }
    std::printf ("    loudness over focus and amount: %+.1f .. %+.1f dB\n", lo, hi);
    OFX_CHECK (hi - lo < 6.0 && lo > -3.0 && hi < 6.0);
}

OFX_TEST (sustain_fuzz_versions)
{
    static const char* names[4] = { "Delta '70", "Aries '73", "Classic '78", "East '94" };
    const double bands[8] = { 63.0, 125.0, 250.0, 500.0, 1000.0, 2000.0, 4000.0, 8000.0 };
    double table[4][8] = {}, notch[4] = {}, at[4] = {}, dist[4] = {}, loud[4] = {}, low[4] = {}, top[4] = {};
    for (int v = 0; v < 4; ++v)
    {
        const auto k = with (SustainFuzz, { { 2, (float) v } });
        const auto r = response (SustainFuzz, k);
        for (int b = 0; b < 8; ++b)
            table[v][b] = r.db (bands[b], 1.0);
        const double reference = 0.5 * (r.db (150.0) + r.db (3000.0));
        double deepest = 1.0e9;
        for (double hz = 300.0; hz < 2000.0; hz *= std::pow (2.0, 1.0 / 12.0))
            if (r.db (hz) < deepest)
            {
                deepest = r.db (hz);
                at[v] = hz;
            }
        notch[v] = reference - deepest;
        dist[v] = thd (SustainFuzz, k);
        loud[v] = loudness (SustainFuzz, k);
        low[v] = r.db (90.0, 1.0);
        top[v] = r.db (4000.0);
    }
    std::printf ("    version      63    125    250    500     1k     2k     4k     8k | notch   at |  THD  loudness\n");
    for (int v = 0; v < 4; ++v)
    {
        std::printf ("    %-11s", names[v]);
        for (double db : table[v])
            std::printf (" %6.1f", db);
        std::printf (" | %4.1f %4.0f | %4.1f  %+5.1f\n", notch[v], at[v], dist[v], loud[v]);
    }
    std::printf ("    east against classic: %+.1f dB below 150 Hz, %+.1f dB at 4 kHz\n", low[3] - low[2], top[3] - top[2]);
    OFX_CHECK_NEAR (notch[0], 7.0, 1.5);
    OFX_CHECK_NEAR (notch[1], 10.0, 1.5);
    OFX_CHECK_NEAR (notch[2], 5.0, 1.5);
    OFX_CHECK_NEAR (notch[3], 4.0, 1.5);
    OFX_CHECK (at[0] > 750.0 && at[0] < 1350.0 && at[1] > 650.0 && at[1] < 1200.0 && at[2] > 650.0 && at[2] < 1200.0 && at[3] > 450.0 && at[3] < 800.0);
    OFX_CHECK_NEAR (low[3] - low[2], 3.0, 1.0);
    OFX_CHECK_NEAR (top[3] - top[2], -4.0, 1.5);
    for (int a = 0; a < 4; ++a)
        for (int b = a + 1; b < 4; ++b)
        {
            double apart = 0.0;
            for (int i = 0; i < 8; ++i) // shape only: the versions are equally loud
                apart = std::max (apart, std::abs (table[a][i] - table[b][i]));
            OFX_CHECK (apart >= 3.0);
        }
    for (int v = 1; v < 4; ++v)
        OFX_CHECK (std::abs (loud[v] - loud[0]) < 1.5);
}

OFX_TEST (sustain_fuzz_tone_sustain_and_aliasing)
{
    for (int v = 0; v < 4; ++v)
    {
        const auto dark = response (SustainFuzz, with (SustainFuzz, { { 1, 0.0f }, { 2, (float) v } })),
                   thin = response (SustainFuzz, with (SustainFuzz, { { 1, 10.0f }, { 2, (float) v } }));
        const double tilt = (thin.db (3000.0) - thin.db (200.0)) - (dark.db (3000.0) - dark.db (200.0));
        // a note that loses 60 dB in 4 s: how long the fuzz stays within 6 dB of its first level
        Signal note = sine (3.0, 220.0, -20.0);
        for (size_t i = 0; i < note.size(); ++i)
            note[i] *= (float) std::pow (10.0, -3.0 * i / (4.0 * fs()));
        const auto out = run (SustainFuzz, with (SustainFuzz, { { 0, 8.0f }, { 2, (float) v } }), note);
        const double first = rms (out, 0.1, 0.2);
        double until = 0.2;
        while (until < 2.9 && toDb (rms (out, until, until + 0.05) / first) > -6.0)
            until += 0.05;
        const double a = alias (SustainFuzz, with (SustainFuzz, { { 0, 10.0f }, { 1, 10.0f }, { 2, (float) v } }));
        std::printf ("    version %d: tone tilt %.1f dB, sustains %.2f s, aliasing %.1f dB\n", v, tilt, until, a);
        OFX_CHECK (tilt >= 15.0 && until >= 1.5 && a < -55.0);
    }
}

OFX_TEST (version_and_voice_changes_do_not_click)
{
    for (const auto& c : { std::pair<int, int> { SustainFuzz, 2 }, std::pair<int, int> { RawDrive, 2 }, std::pair<int, int> { Wah, 4 } })
    {
        auto pedal = createPedal (c.first);
        pedal->prepare (fs(), 128);
        Signal l = sine (1.2, 196.0, -20.0), r = l;
        const auto a = with (c.first, { { c.second, 0.0f } }), b = with (c.first, { { c.second, 1.0f } });
        for (size_t i = 0; i + 128 <= l.size(); i += 128)
        {
            pedal->setKnobs ((i > (size_t) samples (0.6) ? b : a).data(), {});
            pedal->process (l.data() + i, r.data() + i, 128);
        }
        const auto step = [&l] (double from, double to)
        {
            double s = 0.0;
            for (int i = samples (from); i < samples (to); ++i)
                s = std::max (s, (double) std::abs (l[(size_t) i] - l[(size_t) i - 1]));
            return s;
        };
        const double still = std::max (step (0.3, 0.55), step (0.8, 1.1)), during = step (0.59, 0.66);
        std::printf ("    %s: largest step %.4f held, %.4f during the change\n", pedalInfo (c.first).name, still, during);
        OFX_CHECK (during < 1.3 * still);
    }
}

OFX_TEST (later_drives_cpu)
{
    if (ofxtest::skipCpuCheck())
        return;
    for (int type : { (int) ClearDrive, (int) RawDrive, (int) RawDist, (int) SustainFuzz })
    {
        double load = 1.0e9;
        const auto in = noise (1.0, -20.0);
        for (int pass = 0; pass < 3; ++pass)
        {
            const auto start = std::chrono::steady_clock::now();
            run (type, with (type), in);
            load = std::min (load, 100.0 * std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count());
        }
        std::printf ("    cpu %-16s %.2f %%\n", pedalInfo (type).name, load);
        // the budget is set for 48 kHz; at higher rates the figure is only printed
        OFX_CHECK (fs() > 48000.0 || load <= (type == SustainFuzz ? 14.0 : 12.0)); // guards against runaway cost
    }
}

namespace
{
/** The wah's sample loop as it was with its single voice, fed by the same parts. */
Signal wahBefore (const Knobs& k, const Signal& in)
{
    const int mode = stepIndex (pedalInfo (Wah).knobs[0], k[0]);
    const double sens = k[2], q = 2.0 + 8.0 * k[3];
    ofx::dsp::SvfFilter filter;
    ofx::dsp::Lfo lfo;
    Knob position;
    filter.prepare (fs());
    lfo.prepare (fs());
    position.prepare (fs());
    filter.reset();
    lfo.reset();
    position.reset();
    lfo.setFrequency (0.1 * std::pow (60.0, (double) k[2]));
    position.set (k[1]);
    const double up = 1.0 - std::exp (-1.0 / (0.005 * fs())), down = 1.0 - std::exp (-1.0 / (0.120 * fs()));
    double env = 0.0;
    int counter = 0;
    Signal out = in;
    for (auto& s : out)
    {
        const double x = std::abs ((double) s);
        env += (x > env ? up : down) * (x - env);
        const double l01 = lfo.next(), base = position.next();
        if (counter == 0)
        {
            double p = mode == 1 ? base - 0.5 + juce::jlimit (0.0, 1.0, env * (2.0 + 18.0 * sens))
                                 : mode == 2 ? base + 0.5 * l01 : base;
            p = juce::jlimit (0.0, 1.0, p);
            filter.set (ofx::dsp::SvfFilter::Mode::BandPass, 350.0 * std::pow (2200.0 / 350.0, p), q);
        }
        counter = (counter + 1) & 15;
        s = (float) (filter.process (s) * (1.2 + 0.25 * q) + 0.15 * s);
    }
    return out;
}
} // namespace

OFX_TEST (wah_voices)
{
    for (float mode : { 0.0f, 1.0f, 2.0f })
    {
        const auto in = noise (1.0, -20.0);
        const auto k = with (Wah, { { 0, mode }, { 1, 40.0f } });
        const auto now = run (Wah, k, in), before = wahBefore (k, in);
        size_t different = 0;
        for (size_t i = 0; i < in.size(); ++i)
            different += now[i] != before[i] ? 1 : 0;
        OFX_CHECK (different == 0);
    }
    OFX_CHECK (stepIndex (pedalInfo (Wah).knobs[4], 0.5f) == 0); // what older states hold

    double at5k[2] = {}, level[2] = {};
    for (int v = 0; v < 2; ++v)
        for (float position : { 0.0f, 50.0f, 100.0f })
        {
            const auto k = with (Wah, { { 1, position }, { 4, (float) v } });
            const auto r = response (Wah, k);
            double peak = -200.0, at = 0.0;
            for (double hz = 200.0; hz < 4000.0; hz *= std::pow (2.0, 1.0 / 24.0))
                if (r.db (hz, 1.0 / 6.0) > peak)
                {
                    peak = r.db (hz, 1.0 / 6.0);
                    at = hz;
                }
            const auto in = noise (3.0, -20.0);
            const double loud = toDb (rms (run (Wah, k, in)) / rms (in));
            std::printf ("    %s position %3.0f: peak %4.0f Hz %+.1f dB, 5 kHz %+.1f dB, noise level %+.1f dB\n",
                         v == 0 ? "Modern " : "Vintage", position, at, peak, r.db (5000.0), loud);
            if (position == 50.0f)
                level[v] = loud;
            if (position == 100.0f)
                at5k[v] = r.db (5000.0);
            if (v == 1)
                OFX_CHECK (at > (position == 0.0f ? 400.0 : position == 50.0f ? 700.0 : 1300.0)
                           && at < (position == 0.0f ? 520.0 : position == 50.0f ? 950.0 : 1650.0));
        }
    OFX_CHECK (std::abs (level[1] - level[0]) < 1.5);
    OFX_CHECK (at5k[0] - at5k[1] >= 8.0);
}

OFX_TEST (phaser_two_stages_and_changes)
{
    OFX_CHECK (stepIndex (pedalInfo (Phaser).knobs[3], with (Phaser)[3]) == 1); // a new phaser has 4 stages
    for (float feedback : { 40.0f, 100.0f })
    {
        const double two = loudness (Phaser, with (Phaser, { { 2, feedback }, { 3, 0.0f } }));
        const double four = loudness (Phaser, with (Phaser, { { 2, feedback } }));
        std::printf ("    feedback %3.0f: loudness with 2 stages %+.1f dB, with 4 %+.1f dB\n", feedback, two, four);
        OFX_CHECK (std::abs (two - four) < 2.0);
    }
    const auto hot = run (Phaser, with (Phaser, { { 2, 100.0f }, { 3, 0.0f } }), noise (6.0, -12.0));
    OFX_CHECK (rms (hot, 5.0) < 2.0 * rms (hot, 0.3, 1.3));

    auto pedal = createPedal (Phaser);
    pedal->prepare (fs(), 128);
    Signal l = sine (1.2, 196.0, -20.0), r = l;
    for (size_t i = 0; i + 128 <= l.size(); i += 128)
    {
        const float to = i < (size_t) samples (0.4) ? 1.0f : i < (size_t) samples (0.8) ? 3.0f : 0.0f;
        pedal->setKnobs (with (Phaser, { { 1, 0.0f }, { 3, to } }).data(), {});
        pedal->process (l.data() + i, r.data() + i, 128);
    }
    const auto step = [&l] (double from, double to)
    {
        double s = 0.0;
        for (int i = samples (from); i < samples (to); ++i)
            s = std::max (s, (double) std::abs (l[(size_t) i] - l[(size_t) i - 1]));
        return s;
    };
    const double still = std::max ({ step (0.2, 0.39), step (0.6, 0.79), step (1.0, 1.15) });
    const double during = std::max (step (0.39, 0.46), step (0.79, 0.86));
    std::printf ("    largest step %.4f held, %.4f during the changes\n", still, during);
    OFX_CHECK (during < 1.3 * still);
}
