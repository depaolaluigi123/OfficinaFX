// OfficinaFX Rig Chain - tests of the pedals and of the pedal place. GPLv3.
#include <ofx/test/OfxTest.h>

#include <PedalSlot.h>
#include <DelayPedal.h>
#include <../../Octaver/src/NoteFollower.h>
#include <../../Octaver/src/OctaverEngine.h>

#include <array>
#include <chrono>
#include <thread>

using namespace ofx::rigchain;
using ofx::dsp::HostTempo;
using ofxtest::Signal;

namespace
{
using Knobs = std::array<float, kMaxKnobs>;

Knobs defaults (int type)
{
    Knobs k {};
    for (int i = 0; i < kMaxKnobs; ++i)
        k[(size_t) i] = pedalInfo (type).knobs[i].def;
    return k;
}

double fs() { return ofxtest::sampleRate(); }

struct Stereo
{
    Signal l, r;
};

/** Runs a fresh pedal place over `in` in blocks of `block`. */
Stereo run (int type, const Knobs& k, const Signal& in, bool on = true, int block = 256, HostTempo tempo = {})
{
    PedalSlot slot;
    slot.prepare (fs(), block, type, on, k.data(), tempo);
    Stereo s { in, in };
    for (size_t i = 0; i < in.size(); i += (size_t) block)
    {
        const int n = (int) std::min ((size_t) block, in.size() - i);
        slot.process (s.l.data() + i, s.r.data() + i, n, type, on, k.data(), tempo, false);
    }
    return s;
}

/** Peak amplitude of the component at `hz` over [from, from + n). */
double component (const Signal& s, double hz, int from, int n)
{
    double re = 0.0, im = 0.0;
    for (int i = 0; i < n; ++i)
    {
        const double w = 2.0 * ofxtest::kTestPi * hz * i / fs();
        re += s[(size_t) (from + i)] * std::cos (w);
        im += s[(size_t) (from + i)] * std::sin (w);
    }
    return 2.0 * std::sqrt (re * re + im * im) / n;
}

double rms (const Signal& s, int from, int n)
{
    double e = 0.0;
    for (int i = 0; i < n; ++i)
        e += (double) s[(size_t) (from + i)] * s[(size_t) (from + i)];
    return std::sqrt (e / n);
}

double maxStep (const Signal& s, int from, int to)
{
    double m = 0.0;
    for (int i = from + 1; i < to; ++i)
        m = std::max (m, std::abs ((double) s[(size_t) i] - s[(size_t) i - 1]));
    return m;
}

/** Sine with the given RMS level in dB. */
Signal tone (double seconds, double hz, double rmsDb) { return ofxtest::sine (ofxtest::samples (seconds), hz, rmsDb + 3.0103); }
} // namespace

OFX_TEST (table_and_factory)
{
    const auto& nam = pedalInfo (NamPedal);
    OFX_CHECK (knobText (nam.knobs[0], 0.5f) == "5.0"); // gain
    for (int i = 1; i < 5; ++i)
        OFX_CHECK (knobText (nam.knobs[i], 0.5f) == "0.0 dB" && knobText (nam.knobs[i], 0.0f) == "-20.0 dB");
    for (int t = 1; t < kNumPedalTypes; ++t)
    {
        const auto& info = pedalInfo (t);
        OFX_CHECK (info.numKnobs > 0 && info.numKnobs <= kMaxKnobs);
        for (int i = 0; i < info.numKnobs; ++i)
        {
            const auto& d = info.knobs[i];
            OFX_CHECK (d.def >= 0.0f && d.def <= 1.0f);
            OFX_CHECK (knobText (d, d.def).isNotEmpty());
            if (d.law != Law::Steps)
                OFX_CHECK_NEAR (knobPosition (d, knobValue (d, 0.3f)), 0.3, 1.0e-4);
            else
                OFX_CHECK (stepNames (d).size() == (int) d.max + 1);
        }
        OFX_CHECK ((createPedal (t) != nullptr) == (t != NamPedal));
    }
    OFX_CHECK (createPedal (Empty) == nullptr);
}

OFX_TEST (empty_place_is_bit_exact)
{
    std::mt19937 rng (1);
    std::uniform_real_distribution<float> u (-1.0f, 1.0f);
    Signal in (5000);
    for (auto& x : in)
        x = u (rng);
    const auto out = run (Empty, defaults (Empty), in, true, 113);
    OFX_CHECK (out.l == in && out.r == in);
}

OFX_TEST (finite_with_random_knobs_types_and_blocks)
{
    std::mt19937 rng (7);
    std::uniform_real_distribution<float> u (0.0f, 1.0f);
    constexpr int maxBlock = 257;
    double worst = 0.0;
    for (int type = 1; type < kNumPedalTypes; ++type)
    {
        if (type == NamPedal)
            continue;
        PedalSlot slot;
        auto k = defaults (type);
        HostTempo tempo;
        tempo.hasPpq = tempo.playing = true;
        slot.prepare (fs(), maxBlock, type, true, k.data(), tempo);
        bool finite = true, on = true;
        for (int block = 0; block < 120; ++block)
        {
            if (block % 7 == 0)
                for (auto& x : k)
                    x = u (rng) < 0.3f ? (u (rng) < 0.5f ? 0.0f : 1.0f) : u (rng);
            if (block % 23 == 22)
                on = ! on;
            const int n = 1 + (int) (rng() % (block % 11 == 0 ? 900 : maxBlock)); // also longer than prepared
            Signal l ((size_t) n), r ((size_t) n);
            for (int i = 0; i < n; ++i)
            {
                l[(size_t) i] = (u (rng) - 0.5f) * (block % 40 < 20 ? 2.0f : 0.01f);
                r[(size_t) i] = (u (rng) - 0.5f);
            }
            if (block == 50)
                l[0] = std::numeric_limits<float>::quiet_NaN();
            tempo.ppq += 0.01;
            slot.process (l.data(), r.data(), n, type, on, k.data(), tempo, block % 2 == 0);
            if (block >= 52 || block < 50)
                for (int i = 0; i < n; ++i)
                {
                    finite = finite && std::isfinite (l[(size_t) i]) && std::isfinite (r[(size_t) i]);
                    worst = std::max (worst, (double) std::max (std::abs (l[(size_t) i]), std::abs (r[(size_t) i])));
                }
        }
        OFX_CHECK (finite);
    }
    std::printf ("    largest sample with random knobs: %.1f\n", worst);
    OFX_CHECK (worst < 100.0);
}

OFX_TEST (on_off_without_clicks)
{
    for (int type = 1; type < kNumPedalTypes; ++type)
    {
        if (type == NamPedal)
            continue;
        const auto k = defaults (type);
        const auto in = tone (1.5, 220.0, -23.0);
        PedalSlot slot;
        slot.prepare (fs(), 64, type, true, k.data(), {});
        Stereo s { in, in };
        const int third = (int) in.size() / 3;
        for (int i = 0; i < (int) in.size(); i += 64)
        {
            const bool on = i < third || i >= 2 * third;
            slot.process (s.l.data() + i, s.r.data() + i, std::min (64, (int) in.size() - i), type, on, k.data(), {}, false);
        }
        const int ms30 = ofxtest::samples (0.06); // warm-up and fade
        const double steady = std::max (maxStep (s.l, third - ofxtest::samples (0.3), third - 100),
                                        maxStep (in, 0, third));
        const double sw = std::max (maxStep (s.l, third - 64, third + ms30), maxStep (s.l, 2 * third - 64, 2 * third + ms30));
        if (sw > steady * 1.5 + 0.002)
            std::printf ("    %s: step %.4f, steady %.4f\n", pedalInfo (type).name, sw, steady);
        OFX_CHECK (sw <= steady * 1.5 + 0.002);
        // off: the dry signal, delayed by the latency, sample by sample
        const int lat = slot.getLatency();
        bool exact = true;
        for (int i = third + ms30; i < 2 * third - 64; ++i)
            exact = exact && s.l[(size_t) i] == in[(size_t) (i - lat)];
        OFX_CHECK (exact);
    }
}

OFX_TEST (latency_is_the_impulse_position)
{
    for (int type : { (int) Boost, (int) Overdrive, (int) Distortion, (int) Fuzz })
    {
        auto k = defaults (type);
        k[type == Distortion ? 2 : 1] = 1.0f; // brightest tone: least filter delay
        Signal in (2000, 0.0f);
        in[100] = 0.01f;
        PedalSlot probe;
        probe.prepare (fs(), 256, type, true, k.data(), {});
        const int lat = probe.getLatency();
        OFX_CHECK ((type == Boost) == (lat == 0));
        for (bool on : { true, false })
        {
            const auto out = run (type, k, in, on);
            int peak = 0;
            for (int i = 0; i < 2000; ++i)
                if (std::abs (out.l[(size_t) i]) > std::abs (out.l[(size_t) peak]))
                    peak = i;
            std::printf ("    %-10s %s latency %d, impulse at +%d\n", pedalInfo (type).name, on ? "on " : "off", lat, peak - 100);
            if (on)
                OFX_CHECK (peak - 100 >= lat && peak - 100 <= lat + (int) (0.0004 * fs()));
            else
                OFX_CHECK (peak - 100 == lat);
        }
    }
}

OFX_TEST (drive_pedal_measurements)
{
    struct Aim
    {
        int type;
        double gain[4];
        double response[8];
    };
    constexpr double x = 999.0;
    const Aim aims[] = {
        { Overdrive, { 9, 8, 1, -7 }, { x, 0, 4, 9, 12, 12, 3, -20 } },
        { Distortion, { 14, 4, -6, -16 }, { -3, 0, 3, 6, 6, 4, -1, -9 } },
        { Fuzz, { 15, 6, -4, -14 }, { x, x, x, x, x, x, x, x } },
    };
    const double levels[4] = { -43, -33, -23, -13 };
    const double freqs[8] = { 60, 125, 250, 500, 1000, 2000, 4000, 8000 };
    const int from = ofxtest::samples (0.2), n = ofxtest::samples (0.5);
    for (const auto& a : aims)
    {
        const auto k = defaults (a.type);
        std::printf ("    %s\n      gain dB     :", pedalInfo (a.type).name);
        double h3[4], h5[4];
        for (int i = 0; i < 4; ++i)
        {
            const auto out = run (a.type, k, tone (0.8, 220.0, levels[i])).l;
            const double g = ofxtest::toDb (rms (out, from, n)) - levels[i];
            const double f = component (out, 220.0, from, n);
            h3[i] = ofxtest::toDb (component (out, 660.0, from, n) / f);
            h5[i] = ofxtest::toDb (component (out, 1100.0, from, n) / f);
            std::printf (" %6.1f (%+.0f)", g, a.gain[i]);
            OFX_CHECK_NEAR (g, a.gain[i], 3.0);
        }
        std::printf ("\n      3rd dB      : %6.1f %6.1f %6.1f %6.1f\n      5th dB      : %6.1f %6.1f %6.1f %6.1f\n",
                     h3[0], h3[1], h3[2], h3[3], h5[0], h5[1], h5[2], h5[3]);
        if (a.type == Overdrive)
        {
            OFX_CHECK_NEAR (h3[2], -14.0, 3.0);
            OFX_CHECK_NEAR (h3[3], -11.0, 3.0);
        }
        else if (a.type == Distortion)
        {
            OFX_CHECK_NEAR (h3[2], -9.0, 3.0);
            OFX_CHECK_NEAR (h5[2], -14.0, 3.0);
        }
        else
            OFX_CHECK_NEAR (h3[2], -13.0, 3.0);

        const double level = a.type == Fuzz ? -60.0 : -65.0;
        double resp[8];
        for (int i = 0; i < 8; ++i)
            resp[i] = ofxtest::toDb (component (run (a.type, k, tone (0.8, freqs[i], level)).l, freqs[i], from, n));
        const double ref = a.type == Fuzz ? resp[4] : resp[1];
        std::printf ("      response dB :");
        for (int i = 0; i < 8; ++i)
        {
            std::printf (" %g:%.1f", freqs[i], resp[i] - ref);
            if (a.response[i] != x)
                OFX_CHECK_NEAR (resp[i] - ref, a.response[i], 3.0);
        }
        std::printf ("  (rel. %d Hz)\n", a.type == Fuzz ? 1000 : 125);
        if (a.type == Fuzz)
        {
            OFX_CHECK_NEAR (resp[1] - ref, 11.0, 3.0);
            OFX_CHECK_NEAR (resp[3] - ref, 11.0, 4.0);
            OFX_CHECK_NEAR (resp[6] - ref, -12.0, 3.0);
        }
    }
}

OFX_TEST (delay_time_and_tempo_sync)
{
    auto k = defaults (Delay);
    k[2] = 0.0f;
    k[3] = 1.0f;
    k[4] = 1.0f; // wet only
    HostTempo tempo;
    tempo.bpm = 90.0;
    Signal in ((size_t) ofxtest::samples (2.6), 0.0f);
    in[10] = 0.5f;
    // {host, division}: the knob as it is, then 1/4, 1/8 dotted and 1/2 of the host
    const int cases[4][2] = { { 0, 12 }, { 1, 12 }, { 1, 10 }, { 1, 15 } };
    const double expected[4] = { knobValue (pedalInfo (Delay).knobs[0], k[0]) / 1000.0, 60.0 / 90.0, 0.75 * 60.0 / 90.0, 2.0 * 60.0 / 90.0 };
    for (int c = 0; c < 4; ++c)
    {
        k[1] = (float) cases[c][0];
        k[6] = (float) cases[c][1] / 29.0f;
        const auto out = run (Delay, k, in, true, 191, tempo).l;
        int peak = 0;
        for (int i = 0; i < (int) out.size(); ++i)
            if (std::abs (out[(size_t) i]) > std::abs (out[(size_t) peak]))
                peak = i;
        std::printf ("    delay expected %.2f ms, measured %.2f ms\n", 1000.0 * expected[c], 1000.0 * (peak - 10) / fs());
        OFX_CHECK_NEAR ((peak - 10) / fs(), expected[c], 3.0 / fs() + 0.00005);
    }
}

OFX_TEST (tuner_reading_and_mute)
{
    for (double hz : { 82.407, 110.0, 329.628, 443.0 })
    {
        auto k = defaults (Tuner);
        PedalSlot slot;
        slot.prepare (fs(), 128, Tuner, true, k.data(), {});
        auto l = tone (0.6, hz, -20.0);
        auto r = l;
        const auto in = l;
        for (int i = 0; i < (int) l.size(); i += 128)
            slot.process (l.data() + i, r.data() + i, std::min (128, (int) l.size() - i), Tuner, true, k.data(), {}, false);
        const double cents = 1200.0 * std::log2 (std::max (1.0f, slot.getTunerHz()) / hz);
        std::printf ("    tuner %.3f Hz read %.3f (%.2f cents)\n", hz, slot.getTunerHz(), cents);
        OFX_CHECK (std::abs (cents) < 1.0);
        OFX_CHECK (l == in);
        k[1] = 1.0f;
        const auto muted = run (Tuner, k, in);
        OFX_CHECK (rms (muted.l, 0, (int) in.size()) == 0.0);
    }
}

OFX_TEST (tremolo_rate_and_sync)
{
    auto k = defaults (Tremolo);
    k[1] = 1.0f;
    HostTempo tempo;
    tempo.bpm = 100.0;
    for (int sync : { 0, 3 })
    {
        k[3] = (float) sync / 5.0f;
        const double expected = sync == 0 ? knobValue (pedalInfo (Tremolo).knobs[0], k[0]) : 100.0 / 60.0 * 2.0;
        const auto out = run (Tremolo, k, tone (4.0, 1000.0, -20.0), true, 256, tempo).l;
        // envelope: RMS of 2 ms slices, then the component with the largest amplitude
        const int slice = ofxtest::samples (0.002);
        std::vector<double> env;
        for (int i = 0; i + slice <= (int) out.size(); i += slice)
            env.push_back (rms (out, i, slice));
        double mean = 0.0, best = 0.0, bestHz = 0.0;
        for (double e : env)
            mean += e / env.size();
        for (double hz = 0.5; hz < 16.0; hz += 0.02)
        {
            double re = 0.0, im = 0.0;
            for (size_t i = 0; i < env.size(); ++i)
            {
                const double w = 2.0 * ofxtest::kTestPi * hz * i * slice / fs();
                re += (env[i] - mean) * std::cos (w);
                im += (env[i] - mean) * std::sin (w);
            }
            if (re * re + im * im > best)
            {
                best = re * re + im * im;
                bestHz = hz;
            }
        }
        std::printf ("    tremolo expected %.2f Hz, measured %.2f Hz\n", expected, bestHz);
        OFX_CHECK_NEAR (bestHz, expected, 0.06);
    }
}

OFX_TEST (octaver_gives_the_octaves_below)
{
    const int from = ofxtest::samples (0.3), n = ofxtest::samples (0.5);
    for (double hz : { 110.0, 220.0, 440.0 })
        for (int octave : { 1, 2 })
        {
            Knobs k = defaults (Octaver);
            k[0] = octave == 1 ? 0.5f : 0.0f;
            k[1] = octave == 2 ? 0.5f : 0.0f;
            k[2] = 0.0f;
            const auto out = run (Octaver, k, tone (0.8, hz, -20.0)).l;
            const double wanted = component (out, hz / (octave == 1 ? 2 : 4), from, n);
            const double played = component (out, hz, from, n);
            const double level = ofxtest::toDb (wanted / component (tone (0.8, hz, -20.0), hz, from, n));
            std::printf ("    %g Hz octave -%d: %.1f dB of the input, played note %.1f dB below it\n",
                         hz, octave, level, ofxtest::toDb (wanted / std::max (1.0e-12, played)));
            OFX_CHECK (level > -12.0);
            OFX_CHECK (wanted > 3.0 * played);
        }
}

OFX_TEST (type_changes_while_processing)
{
    const int types[] = { Overdrive, Empty, Delay, Distortion, Reverb, Tuner, Chorus, Fuzz, Empty, Boost };
    Knobs k = defaults (Overdrive);
    PedalSlot slot;
    slot.prepare (fs(), 128, Empty, true, k.data(), {});
    const auto in = tone (0.1, 220.0, -23.0);
    bool finite = true;
    double worstStep = 0.0;
    float previous = 0.0f;
    long position = 0;
    auto block = [&] (int type, bool offline)
    {
        float l[128], r[128];
        for (int i = 0; i < 128; ++i, ++position)
            l[i] = r[i] = (float) (0.1 * std::sin (2.0 * ofxtest::kTestPi * 220.0 * position / fs()));
        slot.process (l, r, 128, type, true, k.data(), {}, offline);
        for (float y : l)
        {
            finite = finite && std::isfinite (y);
            worstStep = std::max (worstStep, (double) std::abs (y - previous));
            previous = y;
        }
    };
    for (int type : types)
    {
        k = defaults (type);
        for (int i = 0; i < 500 && slot.getType() != type; ++i)
        {
            block (type, false);
            std::this_thread::sleep_for (std::chrono::milliseconds (1));
        }
        OFX_CHECK (slot.getType() == type);
        for (int i = 0; i < 20; ++i)
            block (type, false);
    }
    // changing faster than the helper can build
    for (int i = 0; i < 400; ++i)
    {
        block (types[(i / 3) % 10], false);
        std::this_thread::sleep_for (std::chrono::milliseconds (1));
    }
    for (int i = 0; i < 500 && slot.getType() != Flanger; ++i)
    {
        block (Flanger, false);
        std::this_thread::sleep_for (std::chrono::milliseconds (1));
    }
    OFX_CHECK (slot.getType() == Flanger);
    OFX_CHECK (finite);
    std::printf ("    largest step during type changes: %.3f\n", worstStep);
    OFX_CHECK (worstStep < 0.15);
    // offline: the new pedal is there within the block that asks for it, after the 10 ms fade
    for (int i = 0; i < (int) (0.012 * fs() / 128) + 1; ++i)
        block (Overdrive, true);
    OFX_CHECK (slot.getType() == Overdrive);
}

// ---------------------------------------------------------------- octave up
namespace
{
/** Amplitude at `hz`, Hann windowed, over [from, from + n). */
double windowed (const Signal& s, double hz, int from, int n)
{
    double re = 0.0, im = 0.0, norm = 0.0;
    for (int i = 0; i < n; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos (2.0 * ofxtest::kTestPi * i / n), a = 2.0 * ofxtest::kTestPi * hz * i / fs();
        re += w * s[(size_t) (from + i)] * std::cos (a);
        im += w * s[(size_t) (from + i)] * std::sin (a);
        norm += w;
    }
    return 2.0 * std::sqrt (re * re + im * im) / norm;
}

Signal octaveUpOnly (const Signal& in)
{
    Knobs k = defaults (Octaver);
    k[0] = k[1] = k[2] = 0.0f;
    k[3] = 0.5f; // unity
    return run (Octaver, k, in).l;
}
} // namespace

OFX_TEST (octaver_pedal_is_the_plugin_engine_in_both_modes)
{
    // two notes and a chord; the pedal against the engine of the plugin set to the same values
    Signal in = tone (0.6, 110.0, -20.0);
    const Signal a = tone (0.6, 220.0, -22.0), b = tone (0.6, 277.18, -24.0);
    for (size_t i = 0; i < a.size(); ++i)
        in.push_back (a[i] + b[i]);
    for (int mode : { 0, 1 })
    {
        Knobs k = defaults (Octaver);
        k[3] = 0.4f;
        k[4] = 0.3f;
        k[5] = (float) mode;
        const auto ped = run (Octaver, k, in).l;
        ofx::octaver::Engine engine;
        engine.prepare (fs());
        ofx::octaver::Params p;
        p.engine = mode;
        p.gain[ofx::octaver::kSub1] = 2.0 * k[0];
        p.gain[ofx::octaver::kSub2] = 2.0 * k[1];
        p.gain[ofx::octaver::kDry] = 2.0 * k[2];
        p.gain[ofx::octaver::kUp1] = 2.0 * k[3];
        p.gain[ofx::octaver::kUp2] = 2.0 * k[4];
        Signal l = in, r = in;
        for (size_t i = 0; i < in.size(); i += 256)
            engine.process (p, l.data() + i, r.data() + i, (int) std::min<size_t> (256, in.size() - i));
        const double null = ofxtest::nullDb (ped, l);
        std::printf ("    %s: null against the engine %.1f dB\n", mode == 0 ? "Mono" : "Poly", null);
        OFX_CHECK (null < -90.0);
    }
    // a state from before the two knobs holds 0.5 in both: Mono, no second octave up
    Knobs old = defaults (Octaver), now = old;
    old[4] = old[5] = 0.5f;
    OFX_CHECK (run (Octaver, old, in).l == run (Octaver, now, in).l);
}

OFX_TEST (harmonizer_and_synth_hear_the_low_strings_of_a_bass)
{
    for (double hz : { 30.87, 41.2 })
    {
        ofx::follow::NoteFollower follower;
        follower.prepare (fs());
        const auto in = tone (0.3, hz, -20.0);
        int heard = -1;
        for (int i = 0; i < (int) in.size() && heard < 0; ++i)
            if (follower.push (in[(size_t) i]))
                heard = i;
        OFX_CHECK (heard >= 0 && heard < ofxtest::samples (0.12));
        OFX_CHECK (std::abs (12.0 * std::log2 (follower.hz() / hz)) < 0.3);
    }
}

OFX_TEST (octaver_octave_up)
{
    const int from = ofxtest::samples (0.5), n = ofxtest::samples (1.0);
    for (double hz : { 110.0, 220.0, 440.0 })
    {
        const auto out = octaveUpOnly (tone (1.6, hz, -20.0));
        const double f = windowed (out, hz, from, n), two = windowed (out, 2.0 * hz, from, n), three = windowed (out, 3.0 * hz, from, n);
        std::printf ("    %g Hz octave +1: 2f over f %.1f dB, over 3f %.1f dB\n", hz,
                     ofxtest::toDb (two / std::max (1.0e-12, f)), ofxtest::toDb (two / std::max (1.0e-12, three)));
        OFX_CHECK (two > 31.6 * f && two > 31.6 * three);
    }
    double low = 100.0, high = -100.0;
    for (double hz = 41.0; hz <= 1300.0; hz *= std::pow (1300.0 / 41.0, 1.0 / 40.0))
    {
        const auto out = octaveUpOnly (tone (1.0, hz, -20.0));
        double e = 0.0;
        const int a = ofxtest::samples (0.4), b = (int) out.size();
        for (int i = a; i < b; ++i)
            e += (double) out[(size_t) i] * out[(size_t) i];
        const double db = ofxtest::toDb (std::sqrt (e / (b - a))) + 20.0; // tone() of this file takes the RMS level
        low = std::min (low, db);
        high = std::max (high, db);
    }
    std::printf ("    octave +1 level of a sine, 41 Hz .. 1.3 kHz: %.2f .. %.2f dB\n", low, high);
    OFX_CHECK (low > -1.5 && high < 1.5);

}

// the mixing products of two notes in the same bands
OFX_TEST (octaver_octave_up_intermodulation)
{
    // two notes: the doubled ones against every mix of them
    const int from = ofxtest::samples (0.5);
    auto in = tone (2.0, 220.0, -20.0);
    const auto other = tone (2.0, 277.0, -20.0);
    for (size_t i = 0; i < in.size(); ++i)
        in[i] += other[i];
    const auto out = octaveUpOnly (in);
    const double first = windowed (out, 440.0, from, ofxtest::samples (1.4)), second = windowed (out, 554.0, from, ofxtest::samples (1.4));
    double worst = 0.0, worstHz = 0.0;
    for (double hz : { 57.0, 114.0, 163.0, 220.0, 277.0, 334.0, 383.0, 497.0, 611.0, 660.0, 717.0, 831.0 })
        if (const double m = windowed (out, hz, from, ofxtest::samples (1.4)); m > worst)
        {
            worst = m;
            worstHz = hz;
        }
    std::printf ("    octave +1 of 220 + 277 Hz: 440 %.1f dB, 554 %.1f dB, worst mix %.1f dB below them (%g Hz)\n",
                 ofxtest::toDb (first) + 17.0, ofxtest::toDb (second) + 17.0, ofxtest::toDb (std::min (first, second) / worst), worstHz);
    OFX_CHECK (std::min (first, second) > 5.62 * worst);
}

OFX_TEST (delay_subdivisions)
{
    const auto& info = pedalInfo (Delay);
    OFX_CHECK (stepNames (info.knobs[6]).size() == 30);
    auto k = defaults (Delay);
    OFX_CHECK (stepNames (info.knobs[6])[stepIndex (info.knobs[6], k[6])] == "1/4" && stepIndex (info.knobs[1], k[1]) == 0);
    HostTempo tempo;
    tempo.bpm = 120.0;
    k[0] = knobPosition (info.knobs[0], 500.0f);
    double worst = 0.0;
    for (int host = 0; host < 2; ++host)
        for (int d = 0; d < 30; ++d)
        {
            k[1] = (float) host;
            k[6] = (float) d / 29.0f;
            const double expected = std::min (4.0, 0.5 * ofx::dsp::syncedBeats (d / 3, d % 3));
            worst = std::max (worst, std::abs (DelayPedal::delaySeconds (k.data(), tempo) - expected));
        }
    std::printf ("    30 divisions, tap 500 ms and host 120 bpm: worst error %.3f ms\n", 1000.0 * worst);
    OFX_CHECK (worst < 1.0e-4);

    // tapped 500 ms, 1/8 dotted: repeats every 375 ms
    k[1] = 0.0f;
    k[6] = 10.0f / 29.0f;
    k[2] = 0.6f;
    k[3] = 1.0f;
    k[4] = 1.0f;
    Signal in ((size_t) ofxtest::samples (1.0), 0.0f);
    in[10] = 0.5f;
    const auto out = run (Delay, k, in, true, 191, tempo).l;
    for (int repeat = 1; repeat <= 2; ++repeat)
    {
        const int centre = 10 + ofxtest::samples (0.375 * repeat);
        int peak = centre - 200;
        for (int i = centre - 200; i < centre + 200; ++i)
            if (std::abs (out[(size_t) i]) > std::abs (out[(size_t) peak]))
                peak = i;
        std::printf ("    1/8 dotted of 500 ms: repeat %d at %.2f ms\n", repeat, 1000.0 * (peak - 10) / fs());
        OFX_CHECK_NEAR ((peak - 10) / fs(), 0.375 * repeat, 0.0004);
    }
}
