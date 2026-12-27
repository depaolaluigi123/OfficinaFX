// OfficinaFX Rig Chain - measurements of the guitar synth. GPLv3.
#include <ofx/test/OfxTest.h>

#include <Pedal.h>

#include <ofx/dsp/Fft.h>

#include <algorithm>
#include <array>
#include <complex>
#include <initializer_list>
#include <random>
#include <vector>

using namespace ofx::rigchain;
using ofxtest::Signal;

namespace
{
using Knobs = std::array<float, kMaxKnobs>;

enum { kSub, kOctave, kVoice, kFilter, kSens, kMix, kDetune, kShape, kRes, kAttack, kSustain, kRelease, kGlide, kRate, kDepth,
       kWave, kSubWave, kType, kTarget };
const char* const waveNames[8] = { "sine", "triangle", "saw", "square", "pulse", "organ", "bell", "breath" };

double fs() { return ofxtest::sampleRate(); }
int samples (double s) { return ofxtest::samples (s); }
double toDb (double v) { return ofxtest::toDb (std::max (v, 1.0e-12)); }

/** The voice alone and open: no sub, octave, detune, envelope colour or LFO. Real values. */
Knobs plain (std::initializer_list<std::pair<int, float>> changes = {})
{
    const auto& info = pedalInfo (GuitarSynth);
    Knobs k {};
    for (int i = 0; i < kMaxKnobs; ++i)
        k[(size_t) i] = info.knobs[i].def;
    const auto set = [&] (int i, float v) { k[(size_t) i] = knobPosition (info.knobs[i], v); };
    set (kSub, 0.0f);
    set (kVoice, 100.0f);
    set (kFilter, 12000.0f);
    set (kSens, 0.0f);
    set (kMix, 100.0f);
    set (kDetune, 0.0f);
    set (kRes, 1.09f); // Q 0.71
    set (kSustain, 100.0f);
    set (kGlide, 0.0f);
    for (const auto& c : changes)
        set (c.first, c.second);
    return k;
}

struct Stereo
{
    Signal l, r;
};

Stereo run (const Knobs& k, const Signal& in)
{
    auto pedal = createPedal (GuitarSynth);
    pedal->prepare (fs(), 128);
    Stereo s { in, in };
    for (size_t i = 0; i < in.size(); i += 128)
    {
        pedal->setKnobs (k.data(), {});
        pedal->process (s.l.data() + i, s.r.data() + i, (int) std::min<size_t> (128, in.size() - i));
    }
    return s;
}

Signal tone (double seconds, double hz, double peakDb = -20.0) { return ofxtest::sine (samples (seconds), hz, peakDb); }

double rms (const Signal& s, double from, double to)
{
    double e = 0.0;
    const int a = samples (from), b = std::min ((int) s.size(), samples (to));
    for (int i = a; i < b; ++i)
        e += (double) s[(size_t) i] * s[(size_t) i];
    return std::sqrt (e / std::max (1, b - a));
}

/** Amplitude of the component at `hz`, Hann windowed. */
double amp (const Signal& s, double hz, double from = 0.5, double to = 1.5)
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

/** Strongest component near `hz` (the tracked pitch is not exact). */
double near (const Signal& s, double hz, double from = 0.5, double to = 1.5)
{
    double best = 0.0;
    for (double f = hz * 0.997; f <= hz * 1.003; f += hz * 0.0005)
        best = std::max (best, amp (s, f, from, to));
    return best;
}

/** Worst component that is no multiple of `base`, relative to the strongest one (dB); 4-term Blackman-Harris. */
double worstAlias (const Signal& s, double base)
{
    constexpr int order = 15, n = 1 << order;
    ofx::dsp::Fft fft (order);
    std::vector<ofx::dsp::Cpx> x ((size_t) n);
    const int from = samples (0.5);
    for (int i = 0; i < n; ++i)
    {
        const double a = 2.0 * ofxtest::kTestPi * i / n;
        x[(size_t) i].re = (double) s[(size_t) (from + i)]
                           * (0.35875 - 0.48829 * std::cos (a) + 0.14128 * std::cos (2 * a) - 0.01168 * std::cos (3 * a));
    }
    fft.forward (x.data());
    std::vector<double> m ((size_t) n / 2);
    for (size_t i = 0; i < m.size(); ++i)
        m[i] = std::max (1.0e-12, std::hypot (x[i].re, x[i].im));
    const double bin = fs() / n;
    // the strongest line (not always the fundamental) gives the exact pitch
    int peak = 6;
    for (int i = peak; i < n / 2 - 1; ++i)
        if (m[(size_t) i] > m[(size_t) peak])
            peak = i;
    const double a = std::log (m[(size_t) peak - 1]), b = std::log (m[(size_t) peak]), c = std::log (m[(size_t) peak + 1]);
    const double at = (peak + 0.5 * (a - c) / (a - 2 * b + c)) * bin;
    const double f = at / std::max (1.0, std::round (at / base));
    double worst = 0.0;
    for (int i = 6; i < std::min (n / 2, (int) (20000.0 / bin)); ++i)
    {
        const double harmonic = std::max (0.0, std::round (i * bin / f));
        if (std::abs (i * bin - harmonic * f) > 7.0 * bin)
            worst = std::max (worst, m[(size_t) i]);
    }
    return toDb (worst / m[(size_t) peak]);
}

/** RMS in slices of `ms`. */
std::vector<double> envelope (const Signal& s, double ms)
{
    std::vector<double> e;
    const int n = samples (0.001 * ms);
    for (int i = 0; i + n <= (int) s.size(); i += n)
        e.push_back (rms (s, i / fs(), (i + n) / fs()));
    return e;
}
} // namespace

OFX_TEST (synth_waves_play_the_note_with_their_harmonics)
{
    for (int w = 0; w < 8; ++w)
        for (double hz : { 82.407, 220.0, 660.0 })
        {
            const auto out = run (plain ({ { kWave, (float) w }, { kShape, w == 6 ? 50.0f : 0.0f } }), tone (1.6, hz)).l;
            const double f = near (out, hz), below = near (out, hz / 2), between = near (out, hz * 1.5 * 1.01);
            OFX_CHECK (f > 0.02 && f > 4.0 * below && f > 4.0 * between);
        }
    const double f0 = 220.0;
    double h[8][9] = {};
    for (int w = 0; w < 8; ++w)
    {
        const auto out = run (plain ({ { kWave, (float) w }, { kShape, w == 6 ? 50.0f : 0.0f } }), tone (1.6, f0)).l;
        for (int n = 1; n <= 8; ++n)
            h[w][n] = near (out, n * f0);
        std::printf ("    %-8s harmonics 2..8 (dB):", waveNames[w]);
        for (int n = 2; n <= 8; ++n)
            std::printf (" %6.1f", toDb (h[w][n] / h[w][1]));
        std::printf ("\n");
    }
    const auto ratio = [&h] (int w, int n) { return h[w][n] / h[w][1]; };
    double thd = 0.0;
    for (int n = 2; n <= 8; ++n)
        thd += ratio (0, n) * ratio (0, n);
    std::printf ("    sine THD %.3f %%\n", 100.0 * std::sqrt (thd));
    OFX_CHECK (std::sqrt (thd) < 0.01);
    for (int n : { 3, 5, 7 })
    {
        OFX_CHECK_NEAR (ratio (1, n) * n * n, 1.0, 0.12); // triangle: odd, 1 / n^2
        OFX_CHECK_NEAR (ratio (3, n) * n, 1.0, 0.12);     // square: odd, 1 / n
    }
    for (int n : { 2, 4, 6 })
        OFX_CHECK (ratio (1, n) < 0.004 && ratio (3, n) < 0.004);
    for (int n = 2; n <= 6; ++n)
        OFX_CHECK_NEAR (ratio (2, n) * n, 1.0, 0.12); // saw: all, 1 / n
    for (int n : { 2, 3, 4, 6, 8 })
        OFX_CHECK (ratio (5, n) > 0.08); // organ drawbars
    OFX_CHECK (ratio (5, 5) < 0.004 && ratio (5, 7) < 0.004 && ratio (4, 2) > 0.5);

    // bell: side bands at 2.5 and 4.5 times the note, between the harmonics
    const auto bell = run (plain ({ { kWave, 6.0f }, { kShape, 50.0f } }), tone (1.6, f0)).l;
    OFX_CHECK (near (bell, 2.5 * f0) > 0.1 * near (bell, f0) && near (bell, 4.5 * f0) > 0.1 * near (bell, f0));
    // at every shape the bell has them and keeps the note itself
    for (float shape : { 0.0f, 60.0f, 100.0f })
    {
        const auto b = run (plain ({ { kWave, 6.0f }, { kShape, shape } }), tone (1.6, f0)).l;
        OFX_CHECK (near (b, 2.5 * f0) > 0.1 * near (b, f0) && near (b, 4.5 * f0) > 0.1 * near (b, f0));
        OFX_CHECK (near (b, f0) > 0.3 * near (b, 2.5 * f0));
    }
    // breath: noise around the note, on a soft sine
    const auto breath = run (plain ({ { kWave, 7.0f } }), tone (1.6, f0)).l;
    const double side = amp (breath, f0 * 1.03), far = amp (breath, f0 * 4.3);
    std::printf ("    breath: %.1f dB at the note, %.1f at +3 %%, %.1f far from it\n", toDb (h[7][1]), toDb (side), toDb (far));
    OFX_CHECK (h[7][1] > 3.0 * side && side > 3.0 * far);
}

OFX_TEST (synth_aliasing_and_loudness)
{
    double worstAll = -200.0;
    for (int w = 0; w < 7; ++w)
    {
        std::printf ("    %-8s aliasing at 1.3 kHz:", waveNames[w]);
        for (float shape : { 0.0f, 50.0f, 100.0f })
        {
            // the bell's side bands (ratio 3.5) lie on multiples of half the note
            const double db = worstAlias (run (plain ({ { kWave, (float) w }, { kShape, shape } }), tone (1.6, 1300.0)).l,
                                          w == 6 ? 650.0 : 1300.0);
            worstAll = std::max (worstAll, db);
            std::printf (" %6.1f", db);
        }
        std::printf (" dB (shape 0 / 50 / 100)\n");
    }
    OFX_CHECK (worstAll < -50.0);

    double low = 100.0, high = -100.0;
    for (int w = 0; w < 8; ++w)
    {
        std::printf ("    %-8s level at 220 Hz:", waveNames[w]);
        for (float shape : { 0.0f, 50.0f, 100.0f })
        {
            const double db = toDb (rms (run (plain ({ { kWave, (float) w }, { kShape, shape } }), tone (1.6, 220.0)).l, 0.5, 1.5));
            low = std::min (low, db);
            high = std::max (high, db);
            std::printf (" %6.1f", db);
        }
        std::printf (" dB\n");
    }
    std::printf ("    loudness of all waves and shapes: %.1f .. %.1f dB\n", low, high);
    OFX_CHECK (high - low < 4.0);
}

OFX_TEST (synth_envelope_and_glide)
{
    // note from 0.2 s to 1.2 s
    Signal in = ofxtest::silence (samples (0.2));
    const auto note = tone (1.0, 220.0);
    in.insert (in.end(), note.begin(), note.end());
    in.resize ((size_t) samples (4.5), 0.0f);
    const auto timing = [&in] (float attack, float sustain, float release)
    {
        const auto e = envelope (run (plain ({ { kAttack, attack }, { kSustain, sustain }, { kRelease, release } }), in).l, 5.0);
        const double steady = e[220]; // at 1.1 s
        size_t first = 0, half = 0, gone = 240;
        while (first < e.size() && e[first] < 0.02 * steady)
            ++first;
        half = first;
        while (half < e.size() && e[half] < 0.5 * steady)
            ++half;
        while (gone < e.size() && e[gone] > 0.01 * steady) // -40 dB
            ++gone;
        return std::array<double, 3> { 5.0 * (half - first), 5.0 * gone - 1200.0, 5.0 * first - 200.0 };
    };
    const auto quick = timing (1.0f, 100.0f, 10.0f), slow = timing (600.0f, 100.0f, 10.0f), tail = timing (1.0f, 100.0f, 1500.0f);
    std::printf ("    onset %.0f ms after the note; half level after %.0f ms (attack 1) and %.0f ms (attack 600)\n",
                 quick[2], quick[0], slow[0]);
    std::printf ("    -40 dB after the note: %.0f ms (release 10), %.0f ms (release 1500)\n", quick[1], tail[1]);
    OFX_CHECK (quick[2] < 100.0 && quick[0] < 30.0);
    OFX_CHECK_NEAR (slow[0], 300.0, 40.0);
    OFX_CHECK (quick[1] < 200.0);
    OFX_CHECK_NEAR (tail[1], 1000.0 + 0.5 * quick[1], 150.0); // 60 dB in 1.5 s

    // a decaying note: Sustain holds it, without it the synth follows the picking
    Signal pluck = tone (2.0, 220.0, -12.0);
    for (size_t i = 0; i < pluck.size(); ++i)
        pluck[i] *= (float) std::exp (-(double) i / (0.7 * fs()));
    const auto follows = run (plain ({ { kSustain, 0.0f } }), pluck).l, holds = run (plain ({ { kSustain, 100.0f } }), pluck).l;
    const double a = toDb (rms (follows, 1.4, 1.5) / rms (follows, 0.3, 0.4)), b = toDb (rms (holds, 1.4, 1.5) / rms (holds, 0.3, 0.4));
    std::printf ("    1.1 s later: %.1f dB with sustain 0, %.1f dB with sustain 100\n", a, b);
    OFX_CHECK (a < -10.0 && b > -3.0);

    // glide: from 220 to 440 Hz, the pitch of the synth 60 ms after the change
    Signal two = tone (1.0, 220.0);
    const auto up = tone (1.0, 440.0);
    two.insert (two.end(), up.begin(), up.end());
    const auto crossings = [] (const Signal& s, double from, double to)
    {
        int n = 0;
        for (int i = samples (from) + 1; i < samples (to); ++i)
            n += s[(size_t) i - 1] < 0.0f && s[(size_t) i] >= 0.0f ? 1 : 0;
        return n / (to - from);
    };
    const auto direct = run (plain ({ { kWave, 0.0f } }), two).l, gliding = run (plain ({ { kWave, 0.0f }, { kGlide, 500.0f } }), two).l;
    std::printf ("    150 ms after a step to 440 Hz: %.0f Hz without glide, %.0f Hz with 500 ms; later %.0f Hz\n",
                 crossings (direct, 1.1, 1.2), crossings (gliding, 1.1, 1.2), crossings (gliding, 1.7, 2.0));
    OFX_CHECK_NEAR (crossings (direct, 1.1, 1.2), 440.0, 15.0);
    OFX_CHECK (crossings (gliding, 1.1, 1.2) > 260.0 && crossings (gliding, 1.1, 1.2) < 400.0);
    OFX_CHECK_NEAR (crossings (gliding, 1.7, 2.0), 440.0, 8.0);
}

OFX_TEST (synth_lfo_filter_types_and_stereo)
{
    const auto in = tone (3.0, 220.0);
    // how much the level and the pitch move, window by window, with each LFO target
    const auto movement = [&in] (float target, float depth)
    {
        const auto out = run (plain ({ { kWave, 2.0f }, { kFilter, 800.0f }, { kShape, 40.0f }, { kRate, 2.0f }, { kDepth, depth }, { kTarget, target } }), in).l;
        double lo = 1.0e9, hi = 0.0, bright[2] = { 1.0e9, 0.0 }, pitch[2] = { 1.0e9, 0.0 };
        for (double t = 0.5; t < 2.45; t += 0.05)
        {
            const double level = rms (out, t, t + 0.05);
            lo = std::min (lo, level);
            hi = std::max (hi, level);
            const double edge = amp (out, 880.0, t, t + 0.05) / std::max (1.0e-9, amp (out, 220.0, t, t + 0.05));
            bright[0] = std::min (bright[0], edge);
            bright[1] = std::max (bright[1], edge);
            double best = 0.0, at = 0.0;
            for (double hz = 180.0; hz < 270.0; hz += 1.0)
                if (const double a = amp (out, hz, t, t + 0.05); a > best)
                {
                    best = a;
                    at = hz;
                }
            pitch[0] = std::min (pitch[0], at);
            pitch[1] = std::max (pitch[1], at);
        }
        return std::array<double, 3> { toDb (hi / lo), toDb (bright[1] / bright[0]), pitch[1] - pitch[0] };
    };
    const auto still = movement (0.0f, 0.0f);
    const char* names[4] = { "pitch", "filter", "shape", "volume" };
    std::array<double, 3> moved[4];
    for (int t = 0; t < 4; ++t)
    {
        moved[t] = movement ((float) t, 100.0f);
        std::printf ("    lfo %-6s: level %.1f dB, 4th harmonic %.1f dB, pitch %.0f Hz (still: %.1f, %.1f, %.0f)\n",
                     names[t], moved[t][0], moved[t][1], moved[t][2], still[0], still[1], still[2]);
    }
    OFX_CHECK (moved[0][2] > 30.0 && moved[1][1] > still[1] + 10.0 && moved[2][1] > still[1] + 3.0 && moved[3][0] > 15.0);

    // filter types on a saw, the corner at 880 Hz
    double g[4][3] = {};
    for (int type = 0; type < 4; ++type)
    {
        const auto out = run (plain ({ { kWave, 2.0f }, { kFilter, 880.0f }, { kType, (float) type } }), tone (1.6, 220.0)).l;
        for (int i = 0; i < 3; ++i)
            g[type][i] = toDb (near (out, i == 0 ? 220.0 : i == 1 ? 880.0 : 3520.0));
        std::printf ("    filter type %d: 220 %.1f, 880 %.1f, 3520 Hz %.1f dB\n", type, g[type][0], g[type][1], g[type][2]);
    }
    OFX_CHECK (g[1][2] < g[0][2] - 9.0 && g[0][0] - g[0][2] > 40.0);
    OFX_CHECK (g[2][1] > g[2][0] + 0.0 - 12.0 && g[2][1] - g[2][2] > g[0][1] - g[0][2] - 14.0);
    OFX_CHECK (g[3][0] < g[0][0] - 15.0 && g[3][2] > g[0][2] + 15.0);

    const auto wide = run (plain ({ { kDetune, 60.0f }, { kWave, 2.0f } }), tone (2.0, 220.0));
    const auto narrow = run (plain ({ { kWave, 2.0f } }), tone (2.0, 220.0));
    double difference = 0.0;
    for (size_t i = 0; i < wide.l.size(); ++i)
        difference = std::max (difference, (double) std::abs (wide.l[i] - wide.r[i]));
    std::printf ("    detune 60: up to %.3f between the sides; without: %s\n", difference, narrow.l == narrow.r ? "identical" : "different");
    OFX_CHECK (difference > 0.02 && narrow.l == narrow.r);
}

OFX_TEST (synth_is_click_free_under_changes)
{
    // every knob jumps every 50 ms while a note is held: no step may be larger than the ones the same
    // settings make by themselves (the edge of a square is a large step and no click)
    std::mt19937 rng (11);
    std::vector<Knobs> settings;
    for (int n = 0; n < 120; ++n)
    {
        Knobs k = plain();
        for (int knob = 0; knob < 19; ++knob)
            if (knob != kMix)
                k[(size_t) knob] = (float) (rng() % 1001) / 1000.0f;
        settings.push_back (k);
    }
    const auto largestStep = [] (const Signal& s, double from)
    {
        double step = 0.0;
        for (size_t i = (size_t) samples (from) + 1; i < s.size(); ++i)
            step = std::max (step, (double) std::abs (s[i] - s[i - 1]));
        return step;
    };
    double still = 0.0;
    for (const auto& k : settings)
        still = std::max (still, largestStep (run (k, tone (1.0, 196.0)).l, 0.3));

    auto pedal = createPedal (GuitarSynth);
    pedal->prepare (fs(), 128);
    Signal l = tone (6.0, 196.0), r = l;
    const size_t every = (size_t) (samples (0.05) / 128 * 128);
    for (size_t i = 0; i + 128 <= l.size(); i += 128)
    {
        pedal->setKnobs (settings[(i / every) % settings.size()].data(), {});
        pedal->process (l.data() + i, r.data() + i, 128);
    }
    const double changing = largestStep (l, 0.0);
    std::printf ("    random knobs: largest step %.3f while changing, %.3f with the settings held\n", changing, still);
    OFX_CHECK (ofxtest::isBounded (l, 4.0f) && ofxtest::isBounded (r, 4.0f) && changing < 1.2 * still);

    // a change of wave alone, against the same note without it
    auto one = createPedal (GuitarSynth);
    one->prepare (fs(), 128);
    Signal a = tone (1.0, 196.0), b = a;
    auto calm = plain ({ { kWave, 0.0f } });
    double before = 0.0, during = 0.0;
    for (size_t i = 0; i + 128 <= a.size(); i += 128)
    {
        const bool changed = i > (size_t) samples (0.6);
        one->setKnobs ((changed ? plain ({ { kWave, 1.0f } }) : calm).data(), {});
        one->process (a.data() + i, b.data() + i, 128);
    }
    for (int i = samples (0.3); i < samples (0.55); ++i)
        before = std::max (before, (double) std::abs (a[(size_t) i] - a[(size_t) i - 1]));
    for (int i = samples (0.59); i < samples (0.65); ++i)
        during = std::max (during, (double) std::abs (a[(size_t) i] - a[(size_t) i - 1]));
    std::printf ("    sine to triangle: largest step %.4f before, %.4f during the change\n", before, during);
    OFX_CHECK (during < 1.3 * before);
}
