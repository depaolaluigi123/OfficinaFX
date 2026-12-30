// OfficinaFX Rig Chain - measurements of what each pedal is for. GPLv3.
#include <ofx/test/OfxTest.h>

#include <Pedal.h>

#include <array>
#include <complex>

using namespace ofx::rigchain;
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

float at (int type, int knob, float value) { return knobPosition (pedalInfo (type).knobs[knob], value); }

double fs() { return ofxtest::sampleRate(); }

/** Left output of a fresh pedal. */
Signal run (int type, const Knobs& k, const Signal& in)
{
    auto pedal = createPedal (type);
    pedal->prepare (fs(), 64);
    Signal l = in, r = in;
    for (size_t i = 0; i < in.size(); i += 64)
    {
        pedal->setKnobs (k.data(), {});
        pedal->process (l.data() + i, r.data() + i, (int) std::min<size_t> (64, in.size() - i));
    }
    return l;
}

double peakOf (const Signal& s, int from, int to)
{
    double p = 0.0;
    for (int i = from; i < to; ++i)
        p = std::max (p, (double) std::abs (s[(size_t) i]));
    return p;
}

double magnitude (const Signal& h, double hz)
{
    std::complex<double> sum {}, z = 1.0;
    const auto step = std::polar (1.0, -2.0 * ofxtest::kTestPi * hz / fs());
    for (float x : h)
    {
        sum += (double) x * z;
        z *= step;
    }
    return std::abs (sum);
}

Signal impulseResponse (int type, const Knobs& k)
{
    Signal in ((size_t) ofxtest::samples (0.5), 0.0f);
    in[0] = 0.1f;
    auto out = run (type, k, in);
    for (auto& x : out)
        x *= 10.0f;
    return out;
}

double sineGainDb (int type, const Knobs& k, double hz, double peakDb)
{
    const auto in = ofxtest::sine (ofxtest::samples (1.0), hz, peakDb);
    const auto out = run (type, k, in);
    const int from = ofxtest::samples (0.7), to = ofxtest::samples (1.0);
    return ofxtest::toDb (peakOf (out, from, to) / peakOf (in, from, to));
}
} // namespace

OFX_TEST (noise_gate_opens_and_closes)
{
    const auto k = defaults (NoiseGate); // -55 dB, 6 dB of hysteresis
    const double open = sineGainDb (NoiseGate, k, 220.0, -40.0), closed = sineGainDb (NoiseGate, k, 220.0, -70.0);
    // a note that decays to 3 dB below the threshold stays open; from silence the same level does not open
    Signal in = ofxtest::sine (ofxtest::samples (0.5), 220.0, -40.0);
    const auto quiet = ofxtest::sine (ofxtest::samples (1.0), 220.0, -58.0);
    in.insert (in.end(), quiet.begin(), quiet.end());
    const auto held = run (NoiseGate, k, in);
    const double stays = ofxtest::toDb (peakOf (held, ofxtest::samples (1.2), (int) held.size()) / ofxtest::fromDb (-58.0));
    const double never = sineGainDb (NoiseGate, k, 220.0, -58.0);
    std::printf ("    gate: -40 dB in %.2f dB, -70 dB in %.1f dB; -58 dB after a note %.2f dB, from silence %.1f dB\n",
                 open, closed, stays, never);
    OFX_CHECK_NEAR (open, 0.0, 0.1);
    OFX_CHECK (closed < -60.0);
    OFX_CHECK_NEAR (stays, 0.0, 0.1);
    OFX_CHECK (never < -60.0);
}

OFX_TEST (compressor_ratio)
{
    auto k = defaults (Compressor); // sustain at centre: threshold -27.5 dB, 4:1
    k[1] = 0.0f;
    const double a = -18.0 + sineGainDb (Compressor, k, 1000.0, -18.0), b = -6.0 + sineGainDb (Compressor, k, 1000.0, -6.0);
    const double low = sineGainDb (Compressor, k, 1000.0, -50.0), lower = sineGainDb (Compressor, k, 1000.0, -40.0);
    std::printf ("    compressor: ratio %.2f above the threshold, %.2f below\n", 12.0 / (b - a), 10.0 / (10.0 + lower - low));
    OFX_CHECK_NEAR (12.0 / (b - a), 4.0, 0.4);
    OFX_CHECK_NEAR (lower, low, 0.1);
}

OFX_TEST (equalizer_band_gains)
{
    const char* names[3] = { "low", "mid", "high" };
    const int knob[3] = { 0, 1, 3 };
    const double probe[3] = { 25.0, 1000.0, 16000.0 };
    for (int band = 0; band < 3; ++band)
        for (double db : { 12.0, -12.0 })
        {
            auto k = defaults (Equalizer);
            k[2] = at (Equalizer, 2, 1000.0f);
            k[(size_t) knob[band]] = at (Equalizer, knob[band], (float) db);
            const auto h = impulseResponse (Equalizer, k);
            const double got = ofxtest::toDb (magnitude (h, probe[band]));
            const double elsewhere = ofxtest::toDb (magnitude (h, probe[band == 2 ? 0 : 2]));
            std::printf ("    eq %-4s %+.0f dB: %+.2f dB at %g Hz, %+.2f dB far away\n", names[band], db, got, probe[band], elsewhere);
            OFX_CHECK_NEAR (got, db, 1.0);
            OFX_CHECK (std::abs (elsewhere) < 1.0);
        }
}

OFX_TEST (wah_peak_frequency)
{
    for (float position : { 0.0f, 0.5f, 1.0f })
    {
        auto k = defaults (Wah);
        k[1] = position;
        const auto h = impulseResponse (Wah, k);
        double best = 0.0, bestHz = 0.0;
        for (double hz = 100.0; hz < 5000.0; hz *= 1.005)
            if (const double m = magnitude (h, hz); m > best)
            {
                best = m;
                bestHz = hz;
            }
        const double expected = 350.0 * std::pow (2200.0 / 350.0, position);
        std::printf ("    wah position %.1f: peak %.0f Hz (%.0f), %.1f dB\n", position, bestHz, expected, ofxtest::toDb (best));
        OFX_CHECK (std::abs (bestHz / expected - 1.0) < 0.06);
    }
}

OFX_TEST (vibrato_and_chorus_delay_excursion)
{
    struct Case
    {
        int type;
        float depth, centreMs, swingMs;
    };
    for (const auto& c : { Case { Vibrato, 1.0f, 5.0f, 3.0f }, Case { Vibrato, 0.4f, 5.0f, 1.2f },
                           Case { Chorus, 1.0f, 7.5f, 2.5f }, Case { Chorus, 0.5f, 7.5f, 1.25f } })
    {
        auto k = defaults (c.type);
        k[0] = at (c.type, 0, 1.0f); // 1 Hz
        k[1] = c.depth;
        if (c.type == Chorus)
        {
            k[2] = 1.0f;
            k[3] = 1.0f; // wet only
        }
        // a click every 20 ms: where its echo lands tells the delay at that moment
        const int period = ofxtest::samples (0.02);
        Signal in ((size_t) ofxtest::samples (3.0), 0.0f);
        for (size_t i = 0; i < in.size(); i += (size_t) period)
            in[i] = 0.5f;
        const auto out = run (c.type, k, in);
        double lo = 1.0e9, hi = 0.0;
        for (int start = ofxtest::samples (0.5) / period * period; start + period <= (int) out.size(); start += period)
        {
            int best = 0;
            for (int i = 1; i < period; ++i)
                if (std::abs (out[(size_t) (start + i)]) > std::abs (out[(size_t) (start + best)]))
                    best = i;
            const double ms = 1000.0 * best / fs();
            lo = std::min (lo, ms);
            hi = std::max (hi, ms);
        }
        std::printf ("    %s depth %.1f: delay %.2f .. %.2f ms (expected %.2f .. %.2f)\n", pedalInfo (c.type).name, c.depth, lo, hi,
                     c.centreMs - c.swingMs, c.centreMs + c.swingMs);
        OFX_CHECK_NEAR (lo, c.centreMs - c.swingMs, 0.15);
        OFX_CHECK_NEAR (hi, c.centreMs + c.swingMs, 0.15);
    }
}

OFX_TEST (phaser_notches)
{
    for (int stages : { 2, 4, 6, 8 })
    {
        auto k = defaults (Phaser);
        k[1] = 0.0f; // no sweep: the corner stays at 600 Hz
        k[2] = 0.0f;
        k[3] = (float) (stages - 2) / 6.0f;
        k[4] = 0.5f;
        const auto h = impulseResponse (Phaser, k);
        std::vector<double> notches;
        double previous = 1.0, before = 1.0, previousHz = 0.0;
        for (double hz = 40.0; hz < 12000.0; hz *= 1.003)
        {
            const double m = magnitude (h, hz);
            if (previous < before && previous < m && previous < 0.2)
                notches.push_back (previousHz);
            before = previous;
            previous = m;
            previousHz = hz;
        }
        std::printf ("    phaser %d stages: notches", stages);
        for (double n : notches)
            std::printf (" %.0f", n);
        std::printf (" Hz\n");
        OFX_CHECK ((int) notches.size() == stages / 2);
        for (int i = 0; i < (int) notches.size() && i < stages / 2; ++i)
        {
            const double corner = std::tan (ofxtest::kTestPi * 600.0 / fs());
            const double expected = std::atan (corner * std::tan (ofxtest::kTestPi * (2 * i + 1) / (2.0 * stages))) * fs() / ofxtest::kTestPi;
            OFX_CHECK (std::abs (notches[(size_t) i] / expected - 1.0) < 0.02);
        }
    }
}

OFX_TEST (reverb_pedal_tail_and_dry)
{
    for (int type = 0; type < 4; ++type)
    {
        auto k = defaults (Reverb);
        k[0] = (float) type / 3.0f;
        Signal in ((size_t) ofxtest::samples (1.0), 0.0f);
        in[0] = 0.5f;
        k[3] = 0.0f;
        OFX_CHECK (run (Reverb, k, in) == in);
        k[3] = 1.0f;
        const auto out = run (Reverb, k, in);
        OFX_CHECK (peakOf (out, ofxtest::samples (0.2), ofxtest::samples (0.4)) > 1.0e-5);
    }
}
