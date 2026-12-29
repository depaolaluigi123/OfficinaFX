// OfficinaFX Rig Chain - tests of the pedals and of the pedal place. GPLv3.
#include <ofx/test/OfxTest.h>

#include <PedalSlot.h>
#include <DelayPedal.h>
#include <TimePedals.h>
#include "OldPedals.h"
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
            k[1] = octave == 1 ? 0.5f : 0.0f;
            k[2] = octave == 2 ? 0.5f : 0.0f;
            k[3] = 0.0f;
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
    k[1] = k[2] = k[3] = 0.0f;
    k[4] = 0.5f; // unity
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
        k[4] = 0.4f;
        k[5] = 0.3f;
        k[0] = (float) mode;
        const auto ped = run (Octaver, k, in).l;
        ofx::octaver::Engine engine;
        engine.prepare (fs());
        ofx::octaver::Params p;
        p.engine = mode;
        p.gain[ofx::octaver::kSub1] = 2.0 * k[1];
        p.gain[ofx::octaver::kSub2] = 2.0 * k[2];
        p.gain[ofx::octaver::kDry] = 2.0 * k[3];
        p.gain[ofx::octaver::kUp1] = 2.0 * k[4];
        p.gain[ofx::octaver::kUp2] = 2.0 * k[5];
        Signal l = in, r = in;
        for (size_t i = 0; i < in.size(); i += 256)
            engine.process (p, l.data() + i, r.data() + i, (int) std::min<size_t> (256, in.size() - i));
        const double null = ofxtest::nullDb (ped, l);
        std::printf ("    %s: null against the engine %.1f dB\n", mode == 0 ? "Mono" : "Poly", null);
        OFX_CHECK (null < -90.0);
    }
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

// ---------------------------------------------------------------- delay, reverb and the new time pedals
namespace
{
/** Sets a knob with steps to one of them. */
void setStep (Knobs& k, int type, int index, int step)
{
    k[(size_t) index] = (float) step / (float) (pedalInfo (type).knobs[index].steps != nullptr
                                                    ? stepNames (pedalInfo (type).knobs[index]).size() - 1 : 1);
}

void setValue (Knobs& k, int type, int index, float value) { k[(size_t) index] = knobPosition (pedalInfo (type).knobs[index], value); }

/** Delay pedal, wet only, 300 ms, the heads at the centre. */
Knobs echo (int mode, int character, bool reverse = false)
{
    auto k = defaults (Delay);
    setValue (k, Delay, 0, 300.0f);
    k[4] = 1.0f;
    setStep (k, Delay, 5, mode);
    setStep (k, Delay, 7, character);
    setStep (k, Delay, 8, reverse ? 1 : 0);
    for (int h = 0; h < 4; ++h)
        setValue (k, Delay, DelayPedal::kPanKnob + h, 0.0f);
    return k;
}

double peakOf (const Signal& s) { double p = 0.0; for (float v : s) p = std::isfinite (v) ? std::max (p, (double) std::abs (v)) : 1.0e30; return p; }

Stereo runPedal (Pedal& pedal, const Knobs& k, const Signal& in)
{
    Stereo s { in, in };
    for (size_t i = 0; i < in.size(); i += 128)
    {
        pedal.setKnobs (k.data(), {});
        pedal.process (s.l.data() + i, s.r.data() + i, (int) std::min<size_t> (128, in.size() - i));
    }
    return s;
}

/** Noise for half a second, then silence. */
Signal burst (double seconds)
{
    Signal in ((size_t) ofxtest::samples (seconds), 0.0f);
    const auto n = ofxtest::noise (ofxtest::samples (0.5), 0.2f, 5);
    std::copy (n.begin(), n.end(), in.begin());
    return in;
}

/** Runs with `before`, then with `after`, and returns the largest step of the output around the change. */
double stepAtChange (int type, const Knobs& before, const Knobs& after, double& steady)
{
    auto pedal = createPedal (type);
    pedal->prepare (fs(), 128);
    const auto in = tone (2.0, 110.0, -20.0);
    Stereo s { in, in };
    const size_t change = in.size() / 2;
    for (size_t i = 0; i < in.size(); i += 128)
    {
        pedal->setKnobs ((i < change ? before : after).data(), {});
        pedal->process (s.l.data() + i, s.r.data() + i, (int) std::min<size_t> (128, in.size() - i));
    }
    const int c = (int) change, w = ofxtest::samples (0.1);
    steady = std::max (maxStep (s.l, c - w, c - 200), maxStep (s.l, (int) s.l.size() - w, (int) s.l.size()));
    return maxStep (s.l, c - 200, c + w);
}
} // namespace

OFX_TEST (delay_old_voices_are_bit_identical)
{
    const auto in = burst (2.0);
    struct Case { int oldMode, mode, character; };
    for (const Case c : { Case { 0, 0, 0 }, Case { 1, 0, 1 }, Case { 2, 0, 2 }, Case { 3, 1, 0 } })
        for (float toneKnob : { 0.2f, 0.9f })
        {
            auto k = echo (c.mode, c.character);
            k[2] = 0.7f;
            k[3] = toneKnob;
            reference::OldDelay old;
            old.mode = c.oldMode;
            old.prepare (fs(), 128);
            DelayPedal now;
            now.prepare (fs(), 128);
            const auto a = runPedal (old, k, in), b = runPedal (now, k, in);
            OFX_CHECK (a.l == b.l && a.r == b.r);
        }
}

namespace
{
/** Heads of the delay pedal on alternate sides. */
void alternatePans (Knobs& k)
{
    for (int h = 0; h < 4; ++h)
        setValue (k, Delay, DelayPedal::kPanKnob + h, h % 2 == 0 ? -50.0f : 50.0f);
}
} // namespace

OFX_TEST (delay_machine_heads)
{
    const auto& info = pedalInfo (Delay);
    const auto names = stepNames (info.knobs[5]);
    OFX_CHECK (names.size() == 6 && names[2] == "Tape Echo" && names[3] == "Drum Echo" && names[5] == "Oil Can");
    for (int mode : { 2, 3, 5 })
    {
        const int heads = mode == 5 ? 2 : 4;
        auto k = echo (mode, 0);
        // the last head at 600 ms, for the drum from its long record head
        setValue (k, Delay, 0, mode == 5 ? 600.0f : mode == 2 ? 300.0f : 150.0f);
        setStep (k, Delay, DelayPedal::kRecordKnob, 1);
        alternatePans (k);
        k[2] = 0.0f;
        k[3] = 1.0f;
        Signal in ((size_t) ofxtest::samples (1.0), 0.0f);
        in[10] = 0.5f;
        const auto out = run (Delay, k, in);
        for (int h = 1; h <= heads; ++h)
        {
            const double share = mode == 3 ? (4.0 + h) / 8.0 : (double) h / heads;
            const int from = 10 + ofxtest::samples (0.6 * share - 0.006), n = ofxtest::samples (0.012);
            const double left = rms (out.l, from, n), right = rms (out.r, from, n);
            OFX_CHECK (left > 1.0e-4);
            if (mode != 5) // alternate sides
                OFX_CHECK (h % 2 == 1 ? left > 1.5 * right : right > 1.5 * left);
        }
    }
}

namespace
{
/** Drum mode, wet only, the last head at 600 ms from the long record head, full volumes, no feedback, brightest tone. */
Knobs drum (int record)
{
    auto k = echo (3, 0);
    setValue (k, Delay, 0, 150.0f);
    k[2] = 0.0f;
    k[3] = 1.0f;
    for (int h = 0; h < 4; ++h)
        setValue (k, Delay, DelayPedal::kVolumeKnob + h, 100.0f);
    setStep (k, Delay, DelayPedal::kRecordKnob, record);
    alternatePans (k);
    return k;
}

/** 500 ms: the heads do not cancel a 110 Hz tone, and the two record heads hear it in antiphase. */
Knobs drum500 (int record)
{
    auto k = drum (record);
    setValue (k, Delay, 0, 125.0f);
    return k;
}
} // namespace

OFX_TEST (delay_heads_repeat_like_echoes)
{
    for (int mode : { 2, 3 })
    {
        auto k = echo (mode, 0); // short record head
        setValue (k, Delay, 0, 350.0f);
        k[2] = 0.5f;
        Signal in ((size_t) ofxtest::samples (2.5), 0.0f);
        in[10] = 0.5f;
        const auto out = run (Delay, k, in);
        double before = 1.0;
        std::printf ("    delay mode %d, echoes:", mode);
        for (int i = 1; i <= 12; ++i)
        {
            const double level = rms (out.l, 10 + ofxtest::samples (0.175 * i - 0.006), ofxtest::samples (0.014));
            std::printf (" %.1f", 20.0 * std::log10 (level));
            OFX_CHECK (level > 1.0e-5 && level < 1.03 * before); // never louder than the one before
            before = level;
        }
        std::printf (" dB\n");
    }
}

OFX_TEST (delay_heads_centred_or_on_alternate_sides)
{
    const auto noise = ofxtest::noise (ofxtest::samples (1.5), 0.3f, 7);
    for (int mode : { 2, 3 })
    {
        auto k = echo (mode, 0);
        for (int h = 0; h < 4; ++h)
            OFX_CHECK_NEAR (knobValue (pedalInfo (Delay).knobs[DelayPedal::kPanKnob + h], defaults (Delay)[DelayPedal::kPanKnob + h]),
                            h % 2 == 0 ? -50.0 : 50.0, 1.0e-3);
        const auto centred = run (Delay, k, noise);
        OFX_CHECK (centred.l == centred.r);
        auto on = k;
        alternatePans (on);
        const auto sides = run (Delay, on, noise);
        OFX_CHECK (sides.l != sides.r);
        for (const auto& pair : { std::pair<Knobs, Knobs> { k, on }, { on, k } })
        {
            double steady = 0.0;
            const double step = stepAtChange (Delay, pair.first, pair.second, steady);
            OFX_CHECK (step < 2.0 * steady + 0.01);
        }
    }
    // the volumes work in the tape too
    auto mute = echo (2, 0);
    for (int h = 0; h < 4; ++h)
        setValue (mute, Delay, DelayPedal::kVolumeKnob + h, 0.0f);
    OFX_CHECK (ofxtest::peakLinear (run (Delay, mute, noise).l, 0, noise.size()) == 0.0);
}

OFX_TEST (typed_values_of_every_knob)
{
    int checked = 0;
    for (int type = 1; type < kNumPedalTypes; ++type)
        for (int i = 0; i < pedalInfo (type).numKnobs; ++i)
        {
            const auto& d = pedalInfo (type).knobs[i];
            for (float at : { 0.0f, 0.13f, 0.37f, 0.5f, 0.81f, 1.0f })
            {
                // what the knob shows, typed again, shows the same
                const auto shown = knobText (d, at);
                float k = -1.0f;
                const bool ok = parseKnob (d, shown, {}, k);
                OFX_CHECK (ok && k >= 0.0f && k <= 1.0f && knobText (d, k) == shown);
                if (! ok || knobText (d, k) != shown)
                    std::printf ("    %s, %s: \"%s\" -> \"%s\"\n", pedalInfo (type).name, d.label, shown.toRawUTF8(), knobText (d, k).toRawUTF8());
                ++checked;
            }
            float k = -1.0f;
            for (const char* nothing : { "", "abc", "-", "dB" })
                OFX_CHECK (! parseKnob (d, nothing, {}, k));
            if (d.law == Law::Steps)
                continue;
            OFX_CHECK (parseKnob (d, "999999", {}, k) && k == 1.0f);
            OFX_CHECK (parseKnob (d, "-999999", {}, k) && (k == 0.0f || (d.law == Law::AutoHz && knobValue (d, k) == d.min))); // 0 = Auto
        }
    std::printf ("    %d typed values\n", checked);
    const auto& time = pedalInfo (Delay).knobs[0];
    float a = 0.0f, b = 0.0f;
    OFX_CHECK (parseKnob (time, "1,5 s", {}, a) && parseKnob (time, "1500", {}, b));
    OFX_CHECK_NEAR (a, b, 1.0e-6);
    OFX_CHECK_NEAR (knobValue (time, a), 1500.0f, 0.1);
    const auto& focus = pedalInfo (RawDist).knobs[1];
    OFX_CHECK (parseKnob (focus, "2k", {}, a) && parseKnob (focus, "2 kHz", {}, b) && a == b);
    OFX_CHECK_NEAR (knobValue (focus, a), 2000.0f, 0.1);
    OFX_CHECK (parseKnob (pedalInfo (Delay).knobs[5], "eco a nastro", { "Singolo", "Ping-pong", "Eco a nastro" }, a));
    OFX_CHECK_NEAR (a, 0.4f, 1.0e-6);
}

OFX_TEST (delay_drum_record_heads_volume_and_pan)
{
    Signal in ((size_t) ofxtest::samples (1.0), 0.0f);
    in[10] = 0.5f;
    const int n = ofxtest::samples (0.012);
    for (int record : { 0, 1 }) // short, long
    {
        auto at = [&] (int h) { return 10 + ofxtest::samples (0.6 * (h + 4 * record) / 8.0 - 0.006); };
        for (int h = 1; h <= 4; ++h)
        {
            const int volume = DelayPedal::kVolumeKnob + h - 1, pan = DelayPedal::kPanKnob + h - 1;
            auto k = drum (record);
            setValue (k, Delay, pan, 0.0f);
            const auto full = run (Delay, k, in);
            setValue (k, Delay, volume, 50.0f);
            const auto half = run (Delay, k, in);
            setValue (k, Delay, volume, 0.0f);
            const auto none = run (Delay, k, in);
            const double level = rms (full.l, at (h), n);
            OFX_CHECK (level > 1.0e-4);
            OFX_CHECK_NEAR (rms (full.r, at (h), n), level, 1.0e-6);
            OFX_CHECK_NEAR (rms (half.l, at (h), n), 0.5 * level, 1.0e-6);
            OFX_CHECK (rms (none.l, at (h), n) < 1.0e-6 && rms (none.r, at (h), n) < 1.0e-6);
            setValue (k, Delay, volume, 100.0f);
            setValue (k, Delay, pan, -100.0f);
            const auto left = run (Delay, k, in);
            OFX_CHECK (rms (left.r, at (h), n) < 1.0e-6 && rms (left.l, at (h), n) > 1.4 * level);
        }
    }
    auto mute = drum (0);
    mute[2] = 1.0f;
    for (int h = 0; h < 4; ++h)
        setValue (mute, Delay, DelayPedal::kVolumeKnob + h, 0.0f);
    const auto loud = ofxtest::noise (ofxtest::samples (6.0), 1.0f, 4);
    const auto silent = run (Delay, mute, loud);
    OFX_CHECK (peakOf (silent.l) == 0.0 && peakOf (silent.r) == 0.0);
    for (int record : { 0, 1 })
    {
        auto k = drum (record);
        k[2] = 1.0f;
        for (int h = 0; h < 4; ++h)
            setValue (k, Delay, DelayPedal::kPanKnob + h, 100.0f);
        const auto big = run (Delay, k, loud);
        OFX_CHECK (std::max (peakOf (big.l), peakOf (big.r)) < 12.0);
    }
}

OFX_TEST (delay_every_mode_and_character_is_bounded_and_silent)
{
    const auto loud = ofxtest::noise (ofxtest::samples (6.0), 1.0f, 4);
    double worst = 0.0;
    for (int mode = 0; mode < 6; ++mode)
        for (int character = 0; character < 5; ++character)
            for (int extra = 0; extra < 2; ++extra) // reverse and full modulation
            {
                auto k = echo (mode, character, extra == 1);
                setValue (k, Delay, 0, 100.0f);
                k[2] = k[3] = 1.0f;
                setStep (k, Delay, 9, extra);
                k[10] = k[11] = 1.0f;
                const auto full = run (Delay, k, loud);
                const double p = std::max (peakOf (full.l), peakOf (full.r));
                worst = std::max (worst, p);
                OFX_CHECK (p < 12.0);
                const auto quiet = run (Delay, k, Signal ((size_t) ofxtest::samples (0.5), 0.0f));
                OFX_CHECK (peakOf (quiet.l) < 1.0e-9 && peakOf (quiet.r) < 1.0e-9);
            }
    std::printf ("    delay, full feedback: worst peak %.2f\n", worst);
}

OFX_TEST (delay_character_reverse_and_modulation_only_where_they_belong)
{
    const auto in = burst (2.0);
    for (int mode = 0; mode < 6; ++mode)
    {
        const auto plain = run (Delay, echo (mode, 0), in);
        const bool lines = mode == 0 || mode == 1 || mode == 4;
        std::vector<Signal> heard { plain.l };
        for (int character = 1; character < 5; ++character)
        {
            const auto out = run (Delay, echo (mode, character), in);
            if (! lines)
                OFX_CHECK (out.l == plain.l && out.r == plain.r);
            else
                for (const auto& other : heard)
                    OFX_CHECK (out.l != other);
            heard.push_back (out.l);
        }
        const auto back = run (Delay, echo (mode, 0, true), in);
        OFX_CHECK ((back.l != plain.l) == (mode == 0 || mode == 1));

        // modulation: the knobs do nothing while off, and it changes every mode when on
        auto k = echo (mode, 0);
        k[10] = k[11] = 1.0f;
        const auto off = run (Delay, k, in);
        OFX_CHECK (off.l == plain.l && off.r == plain.r);
        setStep (k, Delay, 9, 1);
        OFX_CHECK (run (Delay, k, in).l != plain.l);
    }
}

OFX_TEST (delay_reverse_plays_backwards)
{
    // a burst with a falling envelope comes back with a rising one
    Signal in ((size_t) ofxtest::samples (2.5), 0.0f);
    const auto t = tone (0.4, 500.0, -9.0);
    for (size_t i = 0; i < t.size(); ++i)
        in[i] = t[i] * (float) (1.0 - (double) i / (double) t.size());
    for (int mode : { 0, 1 })
    {
        auto k = echo (mode, 0, true);
        setValue (k, Delay, 0, 1000.0f);
        k[2] = 0.0f;
        const auto out = run (Delay, k, in);
        const int step = ofxtest::samples (0.02);
        double best = 0.0, last = 0.0;
        int at = 0, rising = 0, total = 0;
        for (int i = 0; i + step <= (int) out.l.size(); i += step)
            if (const double v = rms (out.l, i, step); v > best)
            {
                best = v;
                at = i;
            }
        for (int i = std::max (0, at - 5 * step); i < at; i += step, ++total)
        {
            const double v = rms (out.l, i, step);
            rising += v >= last ? 1 : 0;
            last = v;
        }
        std::printf ("    delay reverse, mode %d: loudest at %.2f s, rising in %d of %d steps before it\n", mode, at / fs(), rising, total);
        OFX_CHECK (best > 0.03 && at > ofxtest::samples (0.4) && rising >= total - 1);
    }
}

OFX_TEST (delay_mono_modulation)
{
    // the same input on both sides: the channels stay equal, so their sum cannot flange
    for (int mode : { 0, 2, 4 })
    {
        auto k = echo (mode, 0);
        setStep (k, Delay, 9, 1);
        const auto still = run (Delay, echo (mode, 0), tone (2.0, 1000.0, -20.0)), stereo = run (Delay, k, tone (2.0, 1000.0, -20.0));
        setStep (k, Delay, DelayPedal::kMonoKnob, 1);
        const auto mono = run (Delay, k, tone (2.0, 1000.0, -20.0));
        OFX_CHECK (stereo.l != stereo.r && mono.l != still.l);
        if (mode != 4) // the diffusers differ between left and right by design
            OFX_CHECK (mono.l == mono.r);
    }
}

OFX_TEST (delay_switches_are_click_free)
{
    const auto base = echo (0, 0);
    auto modulated = base;
    setStep (modulated, Delay, 9, 1);
    auto monoModulated = modulated;
    setStep (monoModulated, Delay, DelayPedal::kMonoKnob, 1);
    for (const auto& pair : { std::pair<Knobs, Knobs> { base, modulated }, { modulated, base }, { modulated, monoModulated }, { monoModulated, modulated }, { base, echo (0, 0, true) },
                              { echo (0, 0, true), base }, { base, echo (2, 0) }, { echo (3, 0), echo (1, 0) }, { base, echo (4, 0) },
                              { drum500 (1), drum500 (0) }, { drum500 (0), drum500 (1) } })
    {
        double steady = 0.0;
        const double step = stepAtChange (Delay, pair.first, pair.second, steady);
        std::printf ("    delay switch: step %.4f, steady %.4f\n", step, steady);
        OFX_CHECK (step < 2.0 * steady + 0.01);
    }
    for (int record : { 0, 1 }) // the tone does not cancel here, so a jump would be seen
    {
        double steady = 0.0;
        const double step = stepAtChange (Delay, drum500 (record), drum500 (1 - record), steady);
        OFX_CHECK (steady > 5.0e-4 && step < 1.5 * steady);
    }
}

OFX_TEST (reverb_types)
{
    const auto names = stepNames (pedalInfo (Reverb).knobs[0]);
    OFX_CHECK (names.size() == 15 && names[2] == "Plate Bright" && names[3] == "Plate Neutral" && names[14] == "Reverse"
               && names[1] == "Room" && names[6] == "Hall");
    Signal click ((size_t) ofxtest::samples (6.0), 0.0f);
    click[10] = 0.5f;
    double length[15], bright[15];
    for (int type = 0; type < 15; ++type)
    {
        auto k = defaults (Reverb);
        setStep (k, Reverb, 0, type);
        k[3] = 0.0f;
        const auto in = burst (1.0);
        const auto dry = run (Reverb, k, in);
        OFX_CHECK (dry.l == in && dry.r == in);
        k[3] = 1.0f;
        OFX_CHECK (peakOf (run (Reverb, k, Signal ((size_t) ofxtest::samples (1.0), 0.0f)).l) == 0.0);
        k[1] = k[2] = 1.0f;
        const double p = peakOf (run (Reverb, k, ofxtest::noise (ofxtest::samples (4.0), 0.5f, 9)).l);
        k[1] = k[2] = 0.5f;
        const auto tail = run (Reverb, k, click);
        const int second = ofxtest::samples (1.0);
        length[type] = rms (tail.l, second, second) / std::max (1.0e-12, rms (tail.l, 0, second));
        double high = 0.0, all = 0.0;
        for (int i = ofxtest::samples (0.5); i < second; ++i) // how much treble the tail keeps
        {
            const double d = (double) tail.l[(size_t) i] - tail.l[(size_t) i - 1], v = tail.l[(size_t) i];
            high += d * d;
            all += v * v;
        }
        bright[type] = high / std::max (1.0e-20, all);
        std::printf ("    reverb %-14s peak %.2f, early rms %.5f, late/early %.5f, high/all %.3f\n", names[type].toRawUTF8(), p,
                     rms (tail.l, 0, second), length[type], bright[type]);
        OFX_CHECK (p < 16.0 && rms (tail.l, ofxtest::samples (0.01), ofxtest::samples (0.5)) > 1.0e-5);
        if (type == 12 || type == 13) // gated and non-linear: nothing after the window
            OFX_CHECK (rms (tail.l, ofxtest::samples (1.5), second) < 1.0e-6);
    }
    OFX_CHECK (bright[2] > bright[3] && bright[3] > bright[4] && bright[4] > bright[5]);
    OFX_CHECK (length[2] < length[3] && length[3] < length[4] && length[4] < length[5]);
}

OFX_TEST (reverb_reverse_type_is_the_old_reverse_reverb)
{
    const auto in = burst (2.0);
    for (float decay : { 0.0f, 0.6f, 1.0f })
    {
        auto k = defaults (Reverb);
        setStep (k, Reverb, 0, 14);
        k[1] = decay;
        k[2] = 0.7f;
        k[3] = 0.4f;
        Knobs o {};
        o[0] = decay;
        o[1] = 0.7f;
        o[2] = 0.4f;
        reference::OldReverseVerb old;
        old.prepare (fs(), 128);
        auto now = createPedal (Reverb);
        now->prepare (fs(), 128);
        const auto a = runPedal (old, o, in), b = runPedal (*now, k, in);
        OFX_CHECK (a.l == b.l && a.r == b.r);
    }
}

OFX_TEST (reverb_type_changes_are_click_free)
{
    for (const auto& pair : { std::pair<int, int> { 3, 14 }, { 14, 6 }, { 6, 12 }, { 12, 7 }, { 8, 2 } })
    {
        auto a = defaults (Reverb), b = a;
        setStep (a, Reverb, 0, pair.first);
        setStep (b, Reverb, 0, pair.second);
        double steady = 0.0;
        const double step = stepAtChange (Reverb, a, b, steady);
        std::printf ("    reverb %d -> %d: step %.4f, steady %.4f\n", pair.first, pair.second, step, steady);
        OFX_CHECK (step < 2.0 * steady + 0.02);
    }
}

OFX_TEST (multi_delay_character_and_ping_pong)
{
    const auto in = burst (2.0);
    auto k = defaults (MultiDelay);
    k[4] = 0.7f;
    k[5] = 0.6f;
    reference::OldMultiDelay old;
    old.prepare (fs(), 128);
    auto now = createPedal (MultiDelay);
    now->prepare (fs(), 128);
    const auto a = runPedal (old, k, in), b = runPedal (*now, k, in);
    OFX_CHECK (a.l == b.l && a.r == b.r);
    std::vector<Signal> heard { b.l };
    for (int character = 1; character < 5; ++character)
    {
        setStep (k, MultiDelay, 6, character);
        const auto out = run (MultiDelay, k, in);
        for (const auto& other : heard)
            OFX_CHECK (out.l != other);
        heard.push_back (out.l);
        k[4] = 1.0f;
        OFX_CHECK (peakOf (run (MultiDelay, k, ofxtest::noise (ofxtest::samples (6.0), 1.0f, 4)).l) < 12.0);
        const auto quiet = run (MultiDelay, k, Signal ((size_t) ofxtest::samples (0.5), 0.0f));
        OFX_CHECK (peakOf (quiet.l) < 1.0e-9 && peakOf (quiet.r) < 1.0e-9);
        k[4] = 0.7f;
    }

    // ping-pong: the taps alternate left and right, and the next trip swaps the sides
    k = defaults (MultiDelay);
    setValue (k, MultiDelay, 0, 800.0f);
    setStep (k, MultiDelay, 2, 2); // four taps
    setStep (k, MultiDelay, 3, 0);
    k[4] = 0.8f;
    k[5] = 1.0f;
    setStep (k, MultiDelay, 7, 1);
    Signal click ((size_t) ofxtest::samples (2.0), 0.0f);
    click[0] = 0.5f;
    const auto out = run (MultiDelay, k, click);
    for (int tap = 1; tap <= 8; ++tap)
    {
        const int from = ofxtest::samples (0.2 * tap - 0.003), n = ofxtest::samples (0.02);
        const double l = rms (out.l, from, n), r = rms (out.r, from, n);
        const bool left = tap <= 4 ? (tap & 1) != 0 : (tap & 1) == 0;
        OFX_CHECK (left ? l > 1.0e-4 && r < 1.0e-6 : r > 1.0e-4 && l < 1.0e-6);
    }
    k[4] = 1.0f;
    OFX_CHECK (peakOf (run (MultiDelay, k, ofxtest::noise (ofxtest::samples (6.0), 1.0f, 4)).l) < 12.0);
    auto off = k;
    setStep (off, MultiDelay, 7, 0);
    double steady = 0.0;
    OFX_CHECK (stepAtChange (MultiDelay, off, k, steady) < 2.0 * steady + 0.02);
}

OFX_TEST (multiband_delay_bands)
{
    OFX_CHECK (pedalWidth (MultibandDelay) == 2 && pedalWidth (Delay) == 2 && pedalWidth (Reverb) == 1);
    auto k = defaults (MultibandDelay);
    for (int band = 0; band < 3; ++band)
        k[(size_t) (3 * band + 1)] = 0.0f;
    k[9] = 1.0f;
    static constexpr double hz[3] = { 60.0, 700.0, 8000.0 }, times[3] = { 0.375, 0.25, 0.125 };
    for (int band = 0; band < 3; ++band)
    {
        Signal in = tone (0.08, hz[band], -12.0);
        in.resize ((size_t) ofxtest::samples (1.0), 0.0f);
        const auto out = run (MultibandDelay, k, in);
        const int n = ofxtest::samples (0.08);
        const double at = rms (out.l, ofxtest::samples (times[band] + 0.005), n);
        std::printf ("    multiband delay, band %d: %.4f at its time, %.6f before\n", band, at, rms (out.l, ofxtest::samples (0.095), ofxtest::samples (0.02)));
        OFX_CHECK (at > 0.05);
        auto muted = k;
        muted[(size_t) (3 * band + 2)] = 0.0f;
        OFX_CHECK (rms (run (MultibandDelay, muted, in).l, ofxtest::samples (times[band] + 0.005), n) < 0.15 * at);

        // synced: 1/4 note at 120 BPM
        auto synced = k;
        setStep (synced, MultibandDelay, 10 + band, 2);
        const auto host = run (MultibandDelay, synced, in, true, 256, HostTempo { 120.0 });
        OFX_CHECK (rms (host.l, ofxtest::samples (0.505), n) > 0.05);
    }

    const auto in = burst (2.0);
    auto dry = k;
    dry[9] = 0.0f;
    const auto through = run (MultibandDelay, dry, in);
    OFX_CHECK (through.l == in && through.r == in);
    for (int character = 0; character < 5; ++character)
        for (int ping = 0; ping < 2; ++ping)
        {
            auto full = defaults (MultibandDelay);
            for (int band = 0; band < 3; ++band)
                full[(size_t) (3 * band + 1)] = 1.0f;
            full[9] = 1.0f;
            setStep (full, MultibandDelay, 13, character);
            setStep (full, MultibandDelay, 14, ping);
            OFX_CHECK (peakOf (run (MultibandDelay, full, ofxtest::noise (ofxtest::samples (6.0), 1.0f, 4)).l) < 12.0);
            const auto quiet = run (MultibandDelay, full, Signal ((size_t) ofxtest::samples (0.5), 0.0f));
            OFX_CHECK (peakOf (quiet.l) < 1.0e-9 && peakOf (quiet.r) < 1.0e-9);
            if (character > 0 && ping == 0)
            {
                auto digital = full;
                setStep (digital, MultibandDelay, 13, 0);
                OFX_CHECK (run (MultibandDelay, full, in).l != run (MultibandDelay, digital, in).l);
            }
        }

    // ping-pong: the low band starts on the left, the middle one on the right, and the repeats cross over
    for (int band = 0; band < 2; ++band)
    {
        auto p = k;
        p[(size_t) (3 * band + 1)] = 0.6f;
        setStep (p, MultibandDelay, 14, 1);
        Signal note = tone (0.08, hz[band], -12.0);
        note.resize ((size_t) ofxtest::samples (1.0), 0.0f);
        const auto out = run (MultibandDelay, p, note);
        for (int repeat = 1; repeat <= 2; ++repeat)
        {
            const int from = ofxtest::samples (times[band] * repeat + 0.01), n = ofxtest::samples (0.06);
            const double l = rms (out.l, from, n), r = rms (out.r, from, n);
            OFX_CHECK ((repeat + band) % 2 == 1 ? l > 3.0 * r : r > 3.0 * l);
        }
    }
}

OFX_TEST (delay_bbd_darkens_and_diffuse_stays_on_time)
{
    double bright[2];
    for (int i = 0; i < 2; ++i)
    {
        const double seconds = i == 0 ? 0.06 : 0.8;
        auto k = echo (0, 3);
        setValue (k, Delay, 0, (float) (1000.0 * seconds));
        k[2] = 0.0f;
        k[3] = 1.0f;
        Signal in ((size_t) ofxtest::samples (1.5), 0.0f);
        const auto n = ofxtest::noise (ofxtest::samples (0.03), 0.3f, 5);
        std::copy (n.begin(), n.end(), in.begin());
        const auto out = run (Delay, k, in);
        double diff = 0.0, all = 0.0;
        for (int s = ofxtest::samples (seconds); s < ofxtest::samples (seconds + 0.035); ++s)
        {
            const double d = (double) out.l[(size_t) s] - out.l[(size_t) s - 1];
            diff += d * d;
            all += (double) out.l[(size_t) s] * out.l[(size_t) s];
        }
        bright[i] = diff / std::max (1.0e-20, all);
    }
    std::printf ("    bucket line brightness: %.4f at 60 ms, %.4f at 800 ms\n", bright[0], bright[1]);
    OFX_CHECK (bright[1] < 0.5 * bright[0]);

    auto k = echo (4, 0);
    setValue (k, Delay, 0, 500.0f);
    k[2] = 0.0f;
    k[3] = 1.0f;
    Signal click ((size_t) ofxtest::samples (1.0), 0.0f);
    click[0] = 0.5f;
    const auto out = run (Delay, k, click);
    double energy = 0.0, moment = 0.0;
    for (size_t s = 0; s < out.l.size(); ++s)
    {
        const double e = (double) out.l[s] * out.l[s] + (double) out.r[s] * out.r[s];
        energy += e;
        moment += e * (double) s;
    }
    const double centre = moment / std::max (1.0e-20, energy) / fs();
    std::printf ("    diffuse: centre of the repeat %.1f ms\n", 1000.0 * centre);
    OFX_CHECK_NEAR (centre, 0.5, 0.012);
}

OFX_TEST (reverb_bloom_rises_and_multiband_ping_pong_is_click_free)
{
    auto k = defaults (Reverb);
    setStep (k, Reverb, 0, 7);
    k[3] = 1.0f;
    Signal click ((size_t) ofxtest::samples (5.0), 0.0f);
    click[10] = 0.5f;
    const auto out = run (Reverb, k, click);
    // from 10 ms: the pedal keeps the dry click
    const double early = rms (out.l, ofxtest::samples (0.01), ofxtest::samples (0.14)), top = rms (out.l, ofxtest::samples (0.8), ofxtest::samples (0.3)),
                 late = rms (out.l, ofxtest::samples (4.0), ofxtest::samples (1.0));
    std::printf ("    bloom: %.6f early, %.6f at the top, %.6f late\n", early, top, late);
    OFX_CHECK (top > 1.5 * early && late < 0.5 * top);

    auto off = defaults (MultibandDelay), on = off;
    setStep (on, MultibandDelay, 14, 1);
    for (const auto& pair : { std::pair<Knobs, Knobs> { off, on }, { on, off } })
    {
        double steady = 0.0;
        const double step = stepAtChange (MultibandDelay, pair.first, pair.second, steady);
        std::printf ("    multiband ping-pong switch: step %.4f, steady %.4f\n", step, steady);
        OFX_CHECK (step < 2.0 * steady + 0.02);
    }
}

/** The heaviest settings of the time pedals (cpu_per_pedal measures the defaults). */
OFX_TEST (cpu_time_pedals_at_their_heaviest)
{
    if (fs() != 44100.0)
        return;
    auto measure = [] (const char* name, int type, const Knobs& k)
    {
        const auto in = ofxtest::noise (48000, 0.1f, 3);
        double best = 1.0e9;
        for (int pass = 0; pass < 3; ++pass)
        {
            auto pedal = createPedal (type);
            pedal->prepare (48000.0, 128);
            const auto start = std::chrono::steady_clock::now();
            runPedal (*pedal, k, in);
            best = std::min (best, std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count());
        }
        std::printf ("    cpu, %% of real time at 48 kHz: %-28s %.2f\n", name, 100.0 * best);
    };
    auto multi = defaults (MultiDelay);
    setStep (multi, MultiDelay, 2, 3);
    setStep (multi, MultiDelay, 6, 3);
    setStep (multi, MultiDelay, 7, 1);
    measure ("multi delay 6 taps BBD ping", MultiDelay, multi);
    auto bands = defaults (MultibandDelay);
    setStep (bands, MultibandDelay, 13, 3);
    measure ("multiband delay BBD", MultibandDelay, bands);
    auto mod = echo (4, 3);
    setStep (mod, Delay, 9, 1);
    measure ("delay diffuse BBD modulation", Delay, mod);
    for (const auto& [name, type] : { std::pair<const char*, int> { "reverb bloom", 7 }, { "reverb gated", 12 }, { "reverb reverse", 14 } })
    {
        auto k = defaults (Reverb);
        setStep (k, Reverb, 0, type);
        measure (name, Reverb, k);
    }
}

// ---------------------------------------------------------------- bucket brigade
namespace
{
/** A 0.3 sine through the shared stage, after two seconds. */
Signal bucket (double ms, double hz)
{
    ofx::dsp::BbdStage stage;
    stage.prepare (fs());
    const int n = ofxtest::samples (2.0);
    Signal out ((size_t) n);
    for (int i = 0; i < 2 * n; ++i)
    {
        const double v = stage.process (0.3 * std::sin (2.0 * ofxtest::kTestPi * hz * i / fs()), ms * 0.001 * fs());
        if (i >= n)
            out[(size_t) (i - n)] = (float) v;
    }
    return out;
}

/** What is neither the tone nor one of its harmonics, relative to the input, in dB. */
double dirt (double ms, double hz)
{
    const auto out = bucket (ms, hz);
    const int n = (int) out.size();
    double total = rms (out, 0, n);
    total *= total;
    for (int h = 1; h * hz < 0.5 * fs(); ++h)
    {
        const double a = component (out, h * hz, 0, n);
        total -= 0.5 * a * a;
    }
    return 10.0 * std::log10 (std::max (1.0e-12, total / (0.5 * 0.3 * 0.3)));
}
} // namespace

OFX_TEST (bucket_brigade_is_clean_and_darker_up_to_half_a_second)
{
    auto level = [] (double ms, double hz)
    { return 20.0 * std::log10 (component (bucket (ms, hz), hz, 0, ofxtest::samples (2.0)) / 0.3); };
    for (double ms : { 200.0, 350.0, 800.0, 1500.0, 3000.0 })
    {
        // -42 dB (-37 at 350 ms) at 48 and 96 kHz; at 44.1 kHz the fast clock of short times folds a little more
        const double low = dirt (ms, 1500.0), high = dirt (ms, 3000.0),
                     limit = fs() < 45000.0 && ms == 200.0 ? -36.0 : ms == 350.0 ? -37.0 : -42.0;
        std::printf ("    BBD dirt, %4.0f ms: 1.5 kHz %.1f dB, 3 kHz %.1f dB\n", ms, low, high);
        OFX_CHECK (low < limit && high < limit);
    }
    for (double ms : { 100.0, 200.0, 350.0, 500.0, 800.0, 1500.0, 3000.0 })
        OFX_CHECK (level (ms, 1500.0) > -2.0);
    OFX_CHECK (level (500.0, 3000.0) < level (200.0, 3000.0) - 3.0);
    for (double ms : { 1500.0, 3000.0 })
        OFX_CHECK (level (ms, 3000.0) > level (600.0, 3000.0) - 0.2);
    ofx::dsp::BbdStage quiet;
    quiet.prepare (fs());
    for (int i = 0; i < 4000; ++i)
        OFX_CHECK (quiet.process (0.0, 0.35 * fs()) == 0.0);
}

/** Single + Analog BBD in the pedal is as loud as in the delay plugin, which applies the shared stage alone. */
OFX_TEST (delay_bucket_brigade_matches_the_delay_plugin)
{
    for (double hz : { 440.0, 1500.0, 3000.0 })
    {
        auto k = echo (0, 3);
        setValue (k, Delay, 0, 350.0f);
        k[2] = 0.0f;
        k[3] = 0.5f;
        Signal in ((size_t) ofxtest::samples (3.0));
        for (size_t i = 0; i < in.size(); ++i)
            in[i] = (float) (0.3 * std::sin (2.0 * ofxtest::kTestPi * hz * (double) i / fs()));
        const auto out = run (Delay, k, in);
        const int n = ofxtest::samples (2.0);
        const double db = 20.0 * std::log10 (rms (out.l, (int) out.l.size() - n, n) / rms (bucket (350.0, hz), 0, n));
        std::printf ("    BBD at %.0f Hz: pedal %+.2f dB against the delay plugin\n", hz, db);
        OFX_CHECK (std::abs (db) < 1.5);
    }
}
