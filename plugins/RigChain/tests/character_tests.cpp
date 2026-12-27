// OfficinaFX Rig Chain - measurements of the pedals with a choice of transistor or tube. GPLv3.
#include <ofx/test/OfxTest.h>

#include <DrivePedals.h>

#include <ofx/dsp/Fft.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <complex>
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

Signal process (Pedal& pedal, const Knobs& k, const Signal& in)
{
    pedal.prepare (fs(), 128);
    Signal l = in, r = in;
    for (size_t i = 0; i < in.size(); i += 128)
    {
        pedal.setKnobs (k.data(), {});
        pedal.process (l.data() + i, r.data() + i, (int) std::min<size_t> (128, in.size() - i));
    }
    return l;
}
Signal run (int type, const Knobs& k, const Signal& in) { return process (*createPedal (type), k, in); }

Signal sine (double seconds, double hz, double peakDb) { return ofxtest::sine (samples (seconds), hz, peakDb); }

double rms (const Signal& s, double from, double to)
{
    double e = 0.0;
    const int a = samples (from), b = std::min ((int) s.size(), samples (to));
    for (int i = a; i < b; ++i)
        e += (double) s[(size_t) i] * s[(size_t) i];
    return std::sqrt (e / std::max (1, b - a));
}

double amp (const Signal& s, double hz, double from = 0.4, double to = 0.9)
{
    std::complex<double> sum {};
    const int a = samples (from), b = std::min ((int) s.size(), samples (to));
    double norm = 0.0;
    for (int i = a; i < b; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos (2.0 * ofxtest::kTestPi * (i - a) / (b - a));
        sum += w * s[(size_t) i] * std::polar (1.0, -2.0 * ofxtest::kTestPi * hz * i / fs());
        norm += w;
    }
    return 2.0 * std::abs (sum) / norm;
}

struct Harmonics
{
    double h2, h3, thd; ///< dB against the fundamental, per cent
};
Harmonics harmonics (int type, const Knobs& k, double peakDb, double hz = 220.0)
{
    const auto out = run (type, k, sine (0.9, hz, peakDb));
    const double one = amp (out, hz);
    double sum = 0.0;
    for (int n = 2; n <= 15; ++n)
        sum += std::pow (amp (out, n * hz), 2);
    return { toDb (amp (out, 2 * hz) / one), toDb (amp (out, 3 * hz) / one), 100.0 * std::sqrt (sum) / one };
}

/** Level of a guitar like signal (a note with its harmonics and some noise), -20 dBFS RMS. */
Signal guitarLike()
{
    std::mt19937 rng (3);
    ofxtest::PortableGauss g (0.0, 1.0);
    Signal s ((size_t) samples (1.5));
    double low = 0.0;
    for (size_t i = 0; i < s.size(); ++i)
    {
        const double t = (double) i / fs();
        double v = 0.0;
        for (int n = 1; n <= 12; ++n)
            v += std::sin (2.0 * ofxtest::kTestPi * 196.0 * n * t + n) / (n * n);
        low += 0.3 * (g (rng) - low);
        s[(size_t) i] = (float) (v + 0.15 * low);
    }
    const auto gain = (float) (ofxtest::fromDb (-20.0) / rms (s, 0.0, 1.5));
    for (auto& x : s)
        x *= gain;
    return s;
}

double loudness (int type, const Knobs& k)
{
    const auto in = guitarLike();
    return toDb (rms (run (type, k, in), 0.5, 1.5) / rms (in, 0.5, 1.5));
}

/** Small signal gain at the octaves 62.5 Hz .. 8 kHz, dB. */
std::array<double, 8> bands (int type, const Knobs& k, double peakDb = -60.0)
{
    std::array<double, 8> out {};
    for (int b = 0; b < 8; ++b)
    {
        const double hz = 62.5 * std::pow (2.0, b);
        const auto in = sine (0.9, hz, peakDb);
        out[(size_t) b] = toDb (amp (run (type, k, in), hz) / amp (in, hz));
    }
    return out;
}

/** Worst line that is no harmonic of a 1.3 kHz sine, against the strongest one, up to 20 kHz. */
double alias (int type, const Knobs& k)
{
    const auto s = run (type, k, sine (1.8, 1300.0, -12.0));
    const int order = 15, size = 1 << order;
    ofx::dsp::Fft fft (order);
    std::vector<ofx::dsp::Cpx> v ((size_t) size);
    const int start = (int) s.size() - size;
    for (int i = 0; i < size; ++i)
    {
        const double x = 2.0 * ofxtest::kTestPi * i / size;
        const double w = 0.35875 - 0.48829 * std::cos (x) + 0.14128 * std::cos (2 * x) - 0.01168 * std::cos (3 * x);
        v[(size_t) i] = {};
        v[(size_t) i].re = static_cast<decltype (v[0].re)> (s[(size_t) (start + i)] * w);
    }
    fft.forward (v.data());
    const double bin = fs() / size;
    double top = 0.0, worst = 0.0;
    for (int i = 8; i < size / 2 && i * bin < 20000.0; ++i)
    {
        const double p = (double) v[(size_t) i].re * v[(size_t) i].re + (double) v[(size_t) i].im * v[(size_t) i].im;
        top = std::max (top, p);
        if (std::abs (i * bin - 1300.0 * std::round (i * bin / 1300.0)) > 7.0 * bin)
            worst = std::max (worst, p);
    }
    return 10.0 * std::log10 (worst / top + 1.0e-30);
}

/** Stereo at 48 kHz, % of real time: every block timed in ten runs and its best taken, so that other
    programs taking the processor do not count. */
double cpu (int type, const Knobs& k)
{
    const int n = 24000;
    std::mt19937 rng (4);
    ofxtest::PortableGauss g (0.0, 0.03);
    Signal in ((size_t) n);
    for (int i = 0; i < n; ++i)
        in[(size_t) i] = (float) (0.1 * std::sin (2.0 * ofxtest::kTestPi * 196.0 * i / 48000.0) + g (rng));
    std::vector<double> best ((size_t) n / 128, 1.0e9);
    for (int pass = 0; pass < 10; ++pass)
    {
        auto pedal = createPedal (type);
        pedal->prepare (48000.0, 128);
        auto l = in, r = in;
        for (size_t b = 0; b < best.size(); ++b)
        {
            const auto start = std::chrono::steady_clock::now();
            pedal->setKnobs (k.data(), {});
            pedal->process (l.data() + 128 * b, r.data() + 128 * b, 128);
            best[b] = std::min (best[b], std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count());
        }
    }
    double sum = 0.0;
    for (double t : best)
        sum += t;
    return 100.0 * sum / (128.0 * (double) best.size() / 48000.0);
}

/** Largest step between samples while the choice goes back and forth, against the steady ones. */
void checkNoClicks (int type, int knob, int choices)
{
    double worst = 0.0;
    for (int to = 1; to < choices; ++to)
    {
        auto pedal = createPedal (type);
        pedal->prepare (fs(), 128);
        Signal l = sine (0.6, 196.0, -20.0), r = l;
        const auto a = with (type, { { knob, 0.0f } }), b = with (type, { { knob, (float) to } });
        for (size_t i = 0; i + 128 <= l.size(); i += 128)
        {
            const double t = (double) i / fs();
            pedal->setKnobs ((t > 0.2 && t < 0.4 ? b : a).data(), {});
            pedal->process (l.data() + i, r.data() + i, 128);
        }
        const auto step = [&] (double from, double until) {
            double m = 0.0;
            for (int i = samples (from); i < samples (until); ++i)
                m = std::max (m, (double) std::abs (l[(size_t) i] - l[(size_t) i - 1]));
            return m;
        };
        const double steady = std::max (step (0.1, 0.199), step (0.3, 0.399)), moving = std::max (step (0.199, 0.25), step (0.399, 0.45));
        worst = std::max (worst, moving / steady);
    }
    std::printf ("    change of type: largest step %.2f of the steady one\n", worst);
    OFX_CHECK (worst < 1.3);
}

/** Any two of the choices differ by 3 dB in an octave band, or by 6 dB in H2 or H3 at -12 dBFS. */
void checkDifferent (const std::vector<std::array<double, 8>>& response, const std::vector<Harmonics>& h)
{
    for (size_t a = 0; a < h.size(); ++a)
        for (size_t b = a + 1; b < h.size(); ++b)
        {
            double tone = 0.0;
            for (int i = 0; i < 8; ++i)
                tone = std::max (tone, std::abs ((response[a][(size_t) i] - response[a][3]) - (response[b][(size_t) i] - response[b][3])));
            const double timbre = std::max (std::abs (std::max (h[a].h2, -60.0) - std::max (h[b].h2, -60.0)), std::abs (h[a].h3 - h[b].h3));
            if (! (tone >= 3.0 || timbre >= 6.0))
                std::printf ("    types %d and %d are close: %.1f dB in tone, %.1f dB in H2/H3\n", (int) a, (int) b, tone, timbre);
            OFX_CHECK (tone >= 3.0 || timbre >= 6.0);
        }
}

struct Row
{
    std::array<double, 8> response;
    Harmonics soft, hot;
    double loud, load;
};

Row measure (int type, const Knobs& k)
{
    return { bands (type, k, type == TransistorFuzz ? -46.0 : -60.0), harmonics (type, k, -30.0), harmonics (type, k, -12.0), loudness (type, k), cpu (type, k) };
}

void print (const char* name, const Row& r)
{
    std::printf ("    %-7s", name);
    for (double v : r.response)
        std::printf (" %5.1f", v);
    std::printf (" | -30: H2 %6.1f H3 %6.1f THD %5.1f | -12: H2 %6.1f H3 %6.1f THD %5.1f | %+.1f dB | %.2f %%\n", r.soft.h2, r.soft.h3,
                 r.soft.thd, r.hot.h2, r.hot.h3, r.hot.thd, r.loud, r.load);
}

/** The treble booster as it was before it had a choice. */
class FormerTrebleBooster : public DrivePedal
{
public:
    void setKnobs (const float* k, const ofx::dsp::HostTempo&) override
    {
        drive.set (dbGain (6.0 + 24.0 * k[0]));
        level.set (dbGain (-4.5) * levelLaw (k[2]));
        if (k[1] != lastTone)
        {
            lastTone = k[1];
            for (auto& p : hp)
                p.set (fs, 1500.0 * std::pow (200.0 / 1500.0, k[1]));
        }
    }

protected:
    void prepareVoice() override {}
    void resetVoice() override
    {
        for (auto& p : hp)
            p.reset();
    }
    double shape (int c, double x, double g) noexcept override
    {
        const double y = hp[c].hp (x) * g, lim = y >= 0.0 ? 0.5 : 0.35;
        return lim * std::tanh (y / lim);
    }

private:
    Pole hp[2];
};
} // namespace

/** Hot strummed chords as a plain cable delivers them: six strings 12 ms apart with a click of the pick,
    -21 dBFS RMS with peaks near -3. */
Signal strums()
{
    static constexpr double strings[6] = { 82.41, 123.47, 164.81, 207.65, 246.94, 329.63 };
    std::mt19937 rng (7);
    ofxtest::PortableGauss g (0.0, 1.0);
    Signal s ((size_t) samples (3.0), 0.0f);
    for (int stroke = 0; stroke < 5; ++stroke)
        for (int string = 0; string < 6; ++string)
        {
            const int from = samples (0.6 * stroke + 0.012 * string);
            for (int i = from; i < std::min ((int) s.size(), from + samples (0.6)); ++i)
            {
                const double t = (double) (i - from) / fs();
                double v = 0.6 * g (rng) * std::exp (-t / 0.003);
                for (int n = 1; n <= 10; ++n)
                    v += std::sin (2.0 * ofxtest::kTestPi * strings[string] * n * t) * std::exp (-t * (1.0 + 0.6 * n) / 0.22) / n;
                s[(size_t) i] += (float) v;
            }
        }
    const auto gain = (float) (ofxtest::fromDb (-21.0) / rms (s, 0.0, 3.0));
    for (auto& x : s)
        x *= gain;
    return s;
}

double peakDb (const Signal& s)
{
    double p = 0.0;
    for (float x : s)
        p = std::max (p, (double) std::abs (x));
    return toDb (p);
}

OFX_TEST (treble_booster_types_are_equally_loud)
{
    static const char* const names[6] = { "Std", "OC44", "OC71", "BC108", "JFET", "MOSFET" };
    const auto hot = strums(), plainer = guitarLike();
    std::printf ("    strums: %.1f dBFS RMS, peak %.1f dBFS\n", toDb (rms (hot, 0.0, 3.0)), peakDb (hot));
    OFX_CHECK (peakDb (hot) > -5.0 && peakDb (hot) < -1.0);
    for (float boost : { 4.0f, 10.0f })
    {
        double low[2] = { 100.0, 100.0 }, high[2] = { -100.0, -100.0 }, standard[2] = {};
        for (int t = 0; t < 6; ++t)
        {
            const auto k = with (TrebleBooster, { { 0, boost }, { 3, (float) t } });
            const auto a = run (TrebleBooster, k, hot), b = run (TrebleBooster, k, plainer);
            const double level[2] = { toDb (rms (a, 0.0, 3.0)), toDb (rms (b, 0.5, 1.5)) };
            std::printf ("    Boost %2.0f %-7s strums %6.1f RMS %6.1f peak | noise %6.1f RMS\n", boost, names[t], level[0], peakDb (a), level[1]);
            for (int i = 0; i < 2; ++i)
            {
                if (t == 0)
                    standard[i] = level[i];
                low[i] = std::min (low[i], level[i]);
                high[i] = std::max (high[i], level[i]);
            }
            if (t == 4 && boost < 5.0f)
                OFX_CHECK (peakDb (a) <= -5.0);
        }
        for (int i = 0; i < 2; ++i)
            OFX_CHECK (boost < 5.0f ? high[i] - low[i] <= 1.5 : high[i] - standard[i] <= 3.0);
    }
}

OFX_TEST (treble_booster_standard_is_the_former_one)
{
    const auto in = guitarLike();
    for (float boost : { 0.2f, 0.9f })
    {
        auto k = with (TrebleBooster);
        k[0] = boost;
        k[1] = 0.3f;
        FormerTrebleBooster former;
        OFX_CHECK (run (TrebleBooster, k, in) == process (former, k, in));
        k[3] = 0.5f; // an old state's untouched knob
        OFX_CHECK (run (TrebleBooster, k, in) == process (former, k, in));
    }
}

OFX_TEST (treble_booster_types)
{
    static const char* const names[6] = { "Std", "OC44", "OC71", "BC108", "JFET", "MOSFET" };
    std::vector<std::array<double, 8>> response;
    std::vector<Harmonics> hot;
    double low = 100.0, high = -100.0;
    std::printf ("    type    gain at 62.5 125 250 500 1k 2k 4k 8k Hz | harmonics of 220 Hz | loudness | CPU 48 kHz | THD 5 %% from\n");
    for (int t = 0; t < 6; ++t)
    {
        const auto k = with (TrebleBooster, { { 3, (float) t } });
        const auto row = measure (TrebleBooster, k);
        print (names[t], row);
        double onset = -60.0;
        while (onset < 0.0 && harmonics (TrebleBooster, k, onset, 1000.0).thd < 5.0)
            onset += 2.0;
        std::printf ("    %-7s THD of 1 kHz reaches 5 %% at %.0f dBFS\n", names[t], onset);
        response.push_back (row.response);
        hot.push_back (row.hot);
        low = std::min (low, row.loud);
        high = std::max (high, row.loud);
        OFX_CHECK (ofxtest::skipCpuCheck() || row.load <= 12.0); // a guard against runaway cost, not the target
    }
    OFX_CHECK (high - low <= 1.5);
    checkDifferent (response, hot);
    checkNoClicks (TrebleBooster, 3, 6);
}

OFX_TEST (treble_booster_aliasing)
{
    static const char* const names[6] = { "Std", "OC44", "OC71", "BC108", "JFET", "MOSFET" };
    for (int t = 0; t < 6; ++t)
    {
        const double def = alias (TrebleBooster, with (TrebleBooster, { { 3, (float) t } }));
        const double full = alias (TrebleBooster, with (TrebleBooster, { { 0, 10.0f }, { 3, (float) t } }));
        std::printf ("    %-7s aliasing at 1.3 kHz: %.1f dB at the defaults, %.1f dB at Boost 10\n", names[t], def, full);
        OFX_CHECK (def < -55.0 && full < -55.0);
    }
}

OFX_TEST (transistor_fuzz_types)
{
    std::printf ("    CPU for comparison: Overdrive %.2f %%, Fuzz %.2f %%\n", cpu (Overdrive, with (Overdrive)), cpu (Fuzz, with (Fuzz)));
    static const char* const names[6] = { "AC128", "NKT275", "OC75", "BC108", "BC109", "2N3904" };
    std::vector<std::array<double, 8>> response;
    std::vector<Harmonics> hot;
    double low = 100.0, high = -100.0;
    for (int t = 0; t < 6; ++t)
    {
        const auto k = with (TransistorFuzz, { { 4, (float) t } });
        const auto row = measure (TransistorFuzz, k);
        print (names[t], row);
        const double loudIn = harmonics (TransistorFuzz, k, -12.0).thd, quietIn = harmonics (TransistorFuzz, k, -32.0).thd;
        const double a = alias (TransistorFuzz, with (TransistorFuzz, { { 0, 10.0f }, { 2, 10.0f }, { 4, (float) t } }));
        std::printf ("    %-7s clean up: THD %.1f %% -> %.1f %% with the input 20 dB lower; aliasing %.1f dB\n", names[t], loudIn, quietIn, a);
        OFX_CHECK (quietIn < loudIn);
        OFX_CHECK (a < -55.0);
        OFX_CHECK (ofxtest::skipCpuCheck() || row.load <= 14.0);
        response.push_back (row.response);
        hot.push_back (row.hot);
        low = std::min (low, row.loud);
        high = std::max (high, row.loud);
    }
    OFX_CHECK (high - low <= 1.5);
    checkDifferent (response, hot);
    checkNoClicks (TransistorFuzz, 4, 6);
}

OFX_TEST (transistor_fuzz_bias_gates_a_decaying_note)
{
    Signal note = sine (2.0, 220.0, -20.0);
    for (size_t i = 0; i < note.size(); ++i)
        note[i] *= (float) std::pow (10.0, -3.0 * i / (2.0 * fs())); // 60 dB in 2 s
    for (int t = 0; t < 6; ++t)
    {
        double until[2];
        for (int b = 0; b < 2; ++b)
        {
            const auto out = run (TransistorFuzz, with (TransistorFuzz, { { 1, b == 0 ? 0.0f : 5.0f }, { 4, (float) t } }), note);
            const double first = rms (out, 0.05, 0.1);
            until[b] = 0.1;
            while (until[b] < 1.95 && toDb (rms (out, until[b], until[b] + 0.05) / first) > -20.0)
                until[b] += 0.05;
        }
        std::printf ("    type %d: within 20 dB of its start for %.2f s at Bias 0, %.2f s at Bias 5\n", t, until[0], until[1]);
        OFX_CHECK (until[0] < 0.6 * until[1]);
    }
}

OFX_TEST (tube_overdrive_tubes)
{
    static const char* const names[6] = { "12AX7", "12AT7", "12AY7", "12AU7", "5751", "6SN7" };
    std::vector<std::array<double, 8>> response;
    std::vector<Harmonics> hot;
    double low = 100.0, high = -100.0;
    for (int t = 0; t < 6; ++t)
    {
        const auto k = with (TubeDrive, { { 5, (float) t } });
        const auto row = measure (TubeDrive, k);
        print (names[t], row);
        // flat at a low level with the tone controls in the middle
        double lo = 100.0, hi = -100.0;
        for (double hz = 60.0; hz <= 5000.0; hz *= std::pow (5000.0 / 60.0, 1.0 / 12.0))
        {
            const auto in = sine (0.9, hz, -60.0);
            const double g = toDb (amp (run (TubeDrive, with (TubeDrive, { { 0, 0.0f }, { 5, (float) t } }), in), hz) / amp (in, hz));
            lo = std::min (lo, g);
            hi = std::max (hi, g);
        }
        const auto gentle = harmonics (TubeDrive, with (TubeDrive, { { 0, 1.0f }, { 5, (float) t } }), -16.0);
        std::printf ("    %-7s 60 Hz..5 kHz spread %.1f dB | drive 1: H2 %.1f H3 %.1f | THD at drive 0/3/5/7/10:", names[t], hi - lo, gentle.h2,
                     gentle.h3);
        double before = 0.0, last = 0.0;
        for (float d : { 0.0f, 3.0f, 5.0f, 7.0f, 10.0f })
        {
            last = harmonics (TubeDrive, with (TubeDrive, { { 0, d }, { 5, (float) t } }), -20.0).thd;
            std::printf (" %.1f", last);
            if (d == 0.0f)
                before = last;
        }
        const double quiet = harmonics (TubeDrive, k, -40.0).thd;
        Signal note = sine (3.0, 220.0, -20.0);
        for (size_t i = 0; i < note.size(); ++i)
            note[i] *= (float) std::pow (10.0, -3.0 * i / (4.0 * fs()));
        const auto out = run (TubeDrive, with (TubeDrive, { { 0, 8.0f }, { 5, (float) t } }), note);
        const double first = rms (out, 0.1, 0.2);
        double until = 0.2;
        while (until < 2.9 && toDb (rms (out, until, until + 0.05) / first) > -6.0)
            until += 0.05;
        const double a = alias (TubeDrive, with (TubeDrive, { { 0, 10.0f }, { 2, 12.0f }, { 5, (float) t } }));
        std::printf (" | -40 dBFS %.1f %% | sustains %.2f s | aliasing %.1f dB\n", quiet, until, a);
        OFX_CHECK (hi - lo <= 6.0);
        OFX_CHECK (gentle.h2 > gentle.h3);
        OFX_CHECK (last > before);
        OFX_CHECK (quiet < row.hot.thd);
        OFX_CHECK (a < (t == 1 ? -62.0 : -60.0)); // the second tube has had the least room
        OFX_CHECK (ofxtest::skipCpuCheck() || row.load <= 14.0);
        response.push_back (row.response);
        hot.push_back (row.hot);
        low = std::min (low, row.loud);
        high = std::max (high, row.loud);
    }
    OFX_CHECK (high - low <= 1.5);
    checkDifferent (response, hot);
    checkNoClicks (TubeDrive, 5, 6);
}
