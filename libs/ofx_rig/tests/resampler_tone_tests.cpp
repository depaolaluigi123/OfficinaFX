// OfficinaFX - tests of the resampler, the tone stack, the knob laws and the reverb. GPLv3.
#include <ofx/test/OfxTest.h>

#include <ofx/rig/GuitarReverb.h>
#include <ofx/rig/KnobLaws.h>
#include <ofx/rig/StreamResampler.h>
#include <ofx/rig/ToneStack.h>

using namespace ofxtest;
using namespace ofx::rig;

namespace
{
Signal roundTrip (const Signal& in, double hostRate, int blockSize, int& latency)
{
    RoundTripResampler r;
    r.prepare (hostRate, 48000.0, 512);
    latency = r.getLatency();
    Signal out (in.size(), 0.0f);
    for (size_t start = 0; start < in.size(); start += (size_t) blockSize)
    {
        const int n = (int) std::min ((size_t) blockSize, in.size() - start);
        r.process (in.data() + start, out.data() + start, n, [] (float*, int) {});
    }
    return out;
}

/** Level of the part of `x` (a settled region) in dB rms. */
double levelDb (const Signal& x, size_t from)
{
    double sum = 0.0;
    for (size_t i = from; i < x.size(); ++i)
        sum += (double) x[i] * x[i];
    return 10.0 * std::log10 (sum / (double) (x.size() - from) + 1.0e-30);
}

/** Noise with most of its energy where a guitar has it (one pole at 1 kHz). */
Signal guitarBandNoise (int n)
{
    auto x = noise (n);
    const double a = std::exp (-2.0 * kTestPi * 1000.0 / sampleRate());
    double y = 0.0;
    for (auto& v : x)
        v = (float) (y = a * y + (1.0 - a) * v);
    return x;
}
} // namespace

OFX_TEST (resampler_round_trip_is_a_pure_delay)
{
    for (double fs : { 44100.0, 88200.0, 96000.0, 192000.0 })
        for (double freq : { 1000.0, 10000.0 })
        {
            const auto in = sine (8192, freq, -6.0, fs);
            int latency = 0;
            const auto out = roundTrip (in, fs, 333, latency);
            OFX_CHECK (latency > 0 && latency < 400);
            double worst = 0.0;
            for (size_t i = 1000; i < in.size(); ++i)
                worst = std::max (worst, std::abs ((double) out[i] - in[i - (size_t) latency]));
            OFX_CHECK (toDb (worst / fromDb (-6.0)) < -70.0);
        }
}

OFX_TEST (resampler_does_not_depend_on_block_sizes)
{
    const auto in = noise (4000, 0.5f);
    int latency = 0;
    const auto reference = roundTrip (in, 44100.0, 512, latency);
    for (int block : { 1, 7, 100, 4000 })
        OFX_CHECK (roundTrip (in, 44100.0, block, latency) == reference);
    int same = -1;
    OFX_CHECK (roundTrip (in, 48000.0, 64, same) == in && same == 0);
}

OFX_TEST (output_ceiling)
{
    for (float x : { 0.0f, 0.3f, -1.0f, 15.8f, -15.8f })
        OFX_CHECK (outputCeiling (x) == x);
    float last = 15.8f;
    for (float x = 16.0f; x < 60.0f; x += 0.5f)
    {
        const float y = outputCeiling (x);
        OFX_CHECK (y > last && y < x && y < 31.63f && outputCeiling (-x) == -y);
        last = y;
    }
    OFX_CHECK (outputCeiling (1.0e9f) < 31.63f);
}

OFX_TEST (knob_laws)
{
    OFX_CHECK (bipolarDb (5.0f) == 0.0f && bipolarDb (0.0f) == -20.0f && bipolarDb (10.0f) == 20.0f);
    OFX_CHECK (gateThresholdDb (0.0f) == -80.0f && gateThresholdDb (10.0f) == -20.0f);
    OFX_CHECK (compThresholdDb (0.0f) == -40.0f && compThresholdDb (10.0f) == 0.0f);
    OFX_CHECK (formatDb (4.0f) == "+4.0 dB" && formatDb (0.0f) == "0.0 dB" && formatDb (-20.0f) == "-20.0 dB");
    const auto knob = makeDbKnob ("level", "Level");
    const juce::AudioProcessorParameter& p = *knob;
    OFX_CHECK (p.getText (1.0f, 64) == "+20.0 dB");
    OFX_CHECK_NEAR (p.getValueForText ("+4.0 dB"), 0.6, 1.0e-6);
}

OFX_TEST (tone_stack_flat_is_bit_exact_and_bands_work)
{
    const double fs = sampleRate();
    ToneStack tone;
    tone.prepare (fs);
    auto l = noise (4096), r = noise (4096, 0.5f, 2);
    const auto wantL = l, wantR = r;
    tone.process (l.data(), r.data(), 4096);
    OFX_CHECK (l == wantL && r == wantR);

    struct Case { float bass, mid, treble; double freq, db; };
    for (const Case c : { Case { 10, 5, 5, 30.0, 20.0 }, Case { 0, 5, 5, 30.0, -20.0 }, Case { 5, 10, 5, 650.0, 20.0 },
                          Case { 5, 5, 10, 15000.0, 20.0 }, Case { 5, 5, 0, 15000.0, -20.0 } })
    {
        tone.setKnobs (c.bass, c.mid, c.treble);
        tone.reset();
        auto x = sine ((int) fs, c.freq, -30.0);
        tone.process (x.data(), nullptr, (int) x.size());
        OFX_CHECK_NEAR (levelDb (x, x.size() / 2) - levelDb (sine ((int) fs, c.freq, -30.0), x.size() / 2), c.db, 1.0);
    }

    // back to the centre while running: bit exact again after the states have died out
    tone.setKnobs (5, 5, 5);
    auto settle = noise ((int) fs / 2);
    tone.process (settle.data(), nullptr, (int) settle.size());
    auto again = wantL;
    tone.process (again.data(), nullptr, 4096);
    OFX_CHECK (again == wantL);
}

OFX_TEST (reverb_dry_at_zero_and_finite_tails)
{
    const double fs = sampleRate();
    const int second = (int) fs;
    GuitarReverb reverb;
    reverb.prepare (fs, 512);
    auto x = noise (4096);
    const auto dry = x;
    auto right = x;
    reverb.process (x.data(), right.data(), 4096);
    OFX_CHECK (x == dry && right == dry);

    for (int type = 0; type < 4; ++type)
    {
        reverb.setType ((GuitarReverb::Type) type);
        reverb.setAmount (10.0f);
        reverb.reset();
        auto l = concat ({ guitarBandNoise (second), silence (8 * second) });
        auto r = l;
        for (size_t start = 0; start < l.size(); start += 480)
            reverb.process (l.data() + start, r.data() + start, (int) std::min ((size_t) 480, l.size() - start));
        double wet = 0.0, dryPower = 0.0;
        const auto source = guitarBandNoise (second);
        for (int i = second / 2; i < second; ++i)
        {
            const double w = (double) l[(size_t) i] - source[(size_t) i];
            wet += w * w;
            dryPower += (double) source[(size_t) i] * source[(size_t) i];
        }
        const double wetDb = 10.0 * std::log10 (wet / dryPower);
        std::printf ("    %s: wet %.1f dB\n", GuitarReverb::typeNames()[type].toRawUTF8(), wetDb);
        OFX_CHECK (wetDb > -5.0 && wetDb < -1.0);
        const auto tail = [&] (double from) { return levelDb (Signal (l.begin() + (long) (from * fs), l.begin() + (long) ((from + 0.2) * fs)), 0); };
        OFX_CHECK (tail (1.1) > -70.0);
        OFX_CHECK (tail (8.5) < tail (1.1) - 45.0);
        for (float v : l)
            if (! std::isfinite (v))
            {
                OFX_CHECK (false);
                break;
            }
    }

    // type and amount changes while processing, then exactly dry again
    reverb.setType (GuitarReverb::Type::Spring);
    reverb.reset();
    for (int block = 0; block < 200; ++block)
    {
        reverb.setType ((GuitarReverb::Type) (block / 7 % 4));
        reverb.setDecay ((float) (block % 11) / 10.0f);
        reverb.setTone ((float) (block % 5) / 4.0f);
        auto b = noise (256, 1.0f, (unsigned) block);
        reverb.process (b.data(), nullptr, 256);
        for (float v : b)
            if (! (std::isfinite (v) && std::abs (v) < 20.0f))
            {
                OFX_CHECK (false);
                break;
            }
    }
    reverb.setAmount (0.0f);
    auto flush = noise (second);
    reverb.process (flush.data(), nullptr, second);
    auto after = dry;
    reverb.process (after.data(), nullptr, 4096);
    OFX_CHECK (after == dry);
}
