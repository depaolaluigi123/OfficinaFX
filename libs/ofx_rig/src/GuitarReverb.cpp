// OfficinaFX - guitar reverb: spring, room, plate and hall. GPLv3.
#include <ofx/rig/GuitarReverb.h>

#include <ofx/dsp/Biquad.h>
#include <ofx/dsp/Diffuser.h>
#include <ofx/dsp/Fdn.h>
#include <ofx/dsp/Math.h>
#include <ofx/dsp/ReverbBlocks.h>
#include <ofx/dsp/SmoothedParam.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace ofx::rig
{
namespace
{
constexpr int kChunk = 64;
constexpr int kSprings = 3;
constexpr int kAllpasses = 80;
constexpr double kDispersion = 0.62;
constexpr double kSpringRt60 = 2.2;

struct TypeSettings
{
    double size, rt60Low, rt60Mid, rt60High, preDelayMs, highPass, lowPass, diffusion, level;
};

// level: brings the wet signal of every type to about the same loudness as the dry one at full mix
constexpr TypeSettings kTypes[14] = {
    { 1.0, 0.0, 0.0, 0.0, 0.0, 120.0, 4500.0, 0.0, 0.45 },  // Spring (its own network)
    { 0.45, 0.6, 0.6, 0.4, 4.0, 140.0, 7000.0, 0.6, 1.50 }, // Room
    { 0.8, 1.6, 1.8, 1.5, 0.0, 180.0, 12000.0, 0.72, 1.07 }, // Plate
    { 1.5, 3.2, 3.0, 1.8, 30.0, 100.0, 6500.0, 0.65, 1.15 }, // Hall
    { 1.5, 3.2, 3.0, 1.8, 0.0, 100.0, 8000.0, 0.72, 1.15 },  // Bloom
    { 1.0, 2.0, 2.2, 1.6, 0.0, 120.0, 9500.0, 0.55, 1.10 },  // Vintage
    // the plate voicings of the reverb plugin, scaled from Plate
    { 0.8, 1.02, 1.44, 1.62, 0.0, 180.0, 16800.0, 0.72, 1.07 }, // Plate bright: short
    { 0.8, 2.11, 2.16, 1.26, 0.0, 180.0, 10200.0, 0.72, 1.07 }, // Plate warm
    { 0.8, 3.00, 2.70, 1.01, 0.0, 180.0, 8400.0, 0.72, 1.07 },  // Plate dark: long
    { 0.6, 1.5, 1.5, 1.2, 8.0, 140.0, 9000.0, 0.70, 1.20 },   // Chamber
    { 0.35, 0.4, 0.45, 0.3, 0.0, 180.0, 9000.0, 0.50, 1.60 }, // Ambience
    { 2.0, 6.0, 5.0, 2.4, 40.0, 80.0, 6000.0, 0.50, 1.10 },   // Church
    { 0.5, 2.0, 2.0, 1.6, 0.0, 160.0, 9000.0, 0.70, 1.30 },   // Gated (the window sets the decay)
    { 0.5, 2.0, 2.0, 1.6, 0.0, 160.0, 8000.0, 0.70, 1.30 }    // Non-linear (likewise)
};

/** One spring: a feedback loop made of a long chain of stretched all-pass sections (high frequencies arrive
    later than low ones, the typical chirp) and a slightly modulated delay. */
struct Spring
{
    std::vector<double> delay, history; // history: kAllpasses * stretch values of each of input and output
    int delayMask = 0, delayPos = 0, stretch = 1, stretchPos = 0;
    double length = 100.0, gain = 0.8, phase = 0.0, inc = 0.0, depth = 0.0, damp = 0.0;

    void prepare (double fs, int index)
    {
        static constexpr double kSeconds[kSprings] = { 0.0331, 0.0413, 0.0369 };
        static constexpr double kRates[kSprings] = { 0.53, 0.89, 1.13 };
        stretch = std::max (1, (int) std::lround (fs / 9500.0));
        history.assign ((size_t) (2 * kAllpasses * stretch), 0.0);
        length = kSeconds[index] * fs;
        depth = 0.00018 * fs;
        inc = dsp::kTwoPi * kRates[index] / fs;
        int size = 16;
        while (size < (int) (length + depth) + 8)
            size <<= 1;
        delay.assign ((size_t) size, 0.0);
        delayMask = size - 1;
        reset();
    }

    void reset() noexcept
    {
        std::fill (delay.begin(), delay.end(), 0.0);
        std::fill (history.begin(), history.end(), 0.0);
        delayPos = stretchPos = 0;
        damp = phase = 0.0;
    }

    void setDecay (double rt60, double fs) noexcept
    {
        const double loop = length + kAllpasses * stretch * (1.0 - kDispersion) / (1.0 + kDispersion);
        gain = std::pow (10.0, -3.0 * loop / (rt60 * fs));
    }

    double process (double x) noexcept
    {
        phase += inc;
        if (phase > dsp::kTwoPi)
            phase -= dsp::kTwoPi;
        const double d = length + depth * std::sin (phase);
        const int whole = (int) d;
        const double frac = d - whole;
        const double a = delay[(size_t) ((delayPos - whole) & delayMask)];
        const double b = delay[(size_t) ((delayPos - whole - 1) & delayMask)];
        const double out = a + frac * (b - a);

        double v = x + gain * out;
        double* in = history.data() + (size_t) stretchPos * kAllpasses;
        double* past = history.data() + (size_t) (stretch + stretchPos) * kAllpasses;
        for (int i = 0; i < kAllpasses; ++i)
        {
            const double y = kDispersion * v + in[i] - kDispersion * past[i];
            in[i] = v;
            past[i] = y;
            v = y;
        }
        if (++stretchPos == stretch)
            stretchPos = 0;

        damp += 0.85 * (v - damp);
        delay[(size_t) (delayPos & delayMask)] = dsp::flushTiny (damp);
        delayPos = (delayPos + 1) & delayMask;
        return out;
    }
};
} // namespace

struct GuitarReverb::Impl
{
    double fs = 44100.0;
    Type wantedType = Type::Spring, type = Type::Spring;
    float amount = 0.0f, decay = 0.5f, tone = 0.5f;
    bool prepared = false, running = false, dirty = true;

    dsp::SmoothedParam wet, fade;
    dsp::Fdn fdn;
    std::array<dsp::Diffuser, 2> diffusers;
    std::array<Spring, kSprings> springs;
    std::array<dsp::Biquad, 2> highPass, lowPass, outLowPass;
    std::vector<double> preDelay[2];
    int preMask = 0, prePos = 0, preSamples = 0;

    std::array<dsp::BloomFir, 2> bloom;
    std::array<dsp::VintageConverter, 2> convIn, convOut;

    // envelope of the gated and non-linear types, started by each new note
    double window = 0.4, sinceOnset = 1.0e9, fastEnv = 0.0, slowEnv = 0.0, envelope = 0.0;
    int lockout = 0;

    bool shaped() const noexcept { return type == Type::Gated || type == Type::NonLinear; }

    double shapeGain (double level) noexcept
    {
        fastEnv = dsp::flushTiny (std::max (level, fastEnv * std::exp (-1.0 / (0.008 * fs))));
        slowEnv = dsp::flushTiny (slowEnv + (level - slowEnv) * (1.0 - std::exp (-1.0 / (0.15 * fs))));
        if (lockout > 0)
            --lockout;
        if (fastEnv > 3.0 * slowEnv && fastEnv > 0.005 && lockout == 0)
        {
            sinceOnset = 0.0;
            lockout = (int) (0.05 * fs);
        }
        sinceOnset += 1.0;
        const double t = sinceOnset / fs;
        const double goal = t >= window ? 0.0 : type == Type::Gated ? 1.0 : 1.0 - t / window;
        // 2 ms to open, 6 ms to close: no clicks
        const double step = 1.0 / ((goal > envelope ? 0.002 : 0.006) * fs);
        envelope += std::clamp (goal - envelope, -step, step);
        return envelope;
    }

    double wetTarget() const noexcept
    {
        const double a = std::clamp ((double) amount / 10.0, 0.0, 1.0);
        return 0.708 * a * std::sqrt (a);
    }

    void configure() noexcept
    {
        const auto& s = kTypes[(int) type];
        const double decayScale = std::pow (2.0, 2.0 * std::clamp ((double) decay, 0.0, 1.0) - 1.0);
        const double toneScale = std::pow (2.0, 3.0 * (std::clamp ((double) tone, 0.0, 1.0) - 0.5));

        const auto hp = dsp::makeBiquadCoeffs (dsp::BiquadType::HighPass, fs, s.highPass, 0.707);
        const auto lp = dsp::makeBiquadCoeffs (dsp::BiquadType::LowPass, fs, s.lowPass * toneScale, 0.707);
        for (int ch = 0; ch < 2; ++ch)
        {
            highPass[(size_t) ch].setCoeffs (hp);
            lowPass[(size_t) ch].setCoeffs (lp);
            outLowPass[(size_t) ch].setCoeffs (lp);
        }
        preSamples = (int) std::lround (s.preDelayMs * 0.001 * fs);

        if (type == Type::Spring)
        {
            for (auto& spring : springs)
                spring.setDecay (kSpringRt60 * decayScale, fs);
        }
        else
        {
            fdn.setSize (s.size);
            const double knob = std::clamp ((double) decay, 0.0, 1.0);
            if (shaped())
            {
                // Decay sets the window; the network itself rings much longer than that
                window = type == Type::Gated ? 0.08 * std::pow (25.0, knob) : 0.1 * std::pow (30.0, knob);
                const double rt = std::max (1.2, (type == Type::Gated ? 8.0 : 5.0) * window);
                fdn.setDecay (rt, rt, 0.8 * rt);
            }
            else
                fdn.setDecay (s.rt60Low * decayScale, s.rt60Mid * decayScale, s.rt60High * decayScale);
            if (type == Type::Bloom)
                for (auto& b : bloom)
                    b.setWindow (dsp::BloomFir::window (s.rt60Mid * decayScale));
            if (type == Type::Vintage)
                fdn.setModulation (5.5, 0.9);
            else
                fdn.setModulation (type == Type::Room ? 1.0 : 2.5, 0.4);
            for (auto& d : diffusers)
                d.setGain (s.diffusion);
        }
        dirty = false;
    }

    void clear() noexcept
    {
        fdn.reset();
        for (auto& d : diffusers)
            d.reset();
        for (auto& s : springs)
            s.reset();
        for (int ch = 0; ch < 2; ++ch)
        {
            highPass[(size_t) ch].reset();
            lowPass[(size_t) ch].reset();
            outLowPass[(size_t) ch].reset();
            std::fill (preDelay[ch].begin(), preDelay[ch].end(), 0.0);
            bloom[(size_t) ch].reset();
            convIn[(size_t) ch].reset();
            convOut[(size_t) ch].reset();
        }
        prePos = 0;
        sinceOnset = 1.0e9;
        fastEnv = slowEnv = envelope = 0.0;
        lockout = 0;
    }

    void process (float* left, float* right, int n) noexcept
    {
        if (! prepared)
            return;
        if (! running)
        {
            if (amount <= 0.0f)
                return;
            type = wantedType;
            configure();
            fdn.setSize (kTypes[(int) type].size);
            wet.setCurrent (0.0);
            fade.setCurrent (1.0);
            running = true;
        }

        for (int start = 0; start < n; start += kChunk)
        {
            const int count = std::min (kChunk, n - start);
            if (wantedType != type)
            {
                fade.setTarget (0.0);
                if (! fade.isSmoothing() && fade.getCurrent() == 0.0)
                {
                    clear();
                    type = wantedType;
                    configure();
                    fade.setTarget (1.0);
                }
            }
            else
                fade.setTarget (1.0);
            if (dirty)
                configure();
            wet.setTarget (wetTarget());

            const auto& s = kTypes[(int) type];
            for (int i = start; i < start + count; ++i)
            {
                const double dryL = left[i];
                const double dryR = right != nullptr ? (double) right[i] : dryL;
                double in[2] = { std::isfinite (dryL) ? dryL : 0.0, std::isfinite (dryR) ? dryR : 0.0 };
                for (int ch = 0; ch < 2; ++ch)
                {
                    in[ch] = lowPass[(size_t) ch].process (highPass[(size_t) ch].process (in[ch]));
                    preDelay[ch][(size_t) (prePos & preMask)] = in[ch];
                    in[ch] = preDelay[ch][(size_t) ((prePos - preSamples) & preMask)];
                }
                prePos = (prePos + 1) & preMask;

                double out[2];
                if (type == Type::Spring)
                {
                    const double mono = 0.5 * (in[0] + in[1]);
                    const double a = springs[0].process (mono), b = springs[1].process (mono), c = springs[2].process (mono);
                    out[0] = a + 0.7 * c;
                    out[1] = b + 0.7 * c;
                }
                else
                {
                    const double level = 0.5 * (std::abs (in[0]) + std::abs (in[1]));
                    if (type == Type::Bloom)
                        for (size_t ch = 0; ch < 2; ++ch)
                            in[ch] = bloom[ch].process (in[ch]);
                    else if (type == Type::Vintage)
                        for (size_t ch = 0; ch < 2; ++ch)
                            in[ch] = convIn[ch].process (in[ch]);
                    fdn.process (diffusers[0].process (in[0]), diffusers[1].process (in[1]), out[0], out[1]);
                    if (type == Type::Vintage)
                        for (size_t ch = 0; ch < 2; ++ch)
                            out[ch] = convOut[ch].process (out[ch]);
                    else if (shaped())
                    {
                        const double gate = shapeGain (level);
                        out[0] *= gate;
                        out[1] *= gate;
                    }
                }

                const double g = s.level * wet.next() * fade.next();
                double y[2];
                for (int ch = 0; ch < 2; ++ch)
                {
                    y[ch] = outLowPass[(size_t) ch].process (out[ch]) * g;
                    if (! std::isfinite (y[ch]))
                    {
                        clear();
                        y[0] = y[1] = 0.0;
                        break;
                    }
                }
                if (right != nullptr)
                {
                    left[i] = (float) (dryL + y[0]);
                    right[i] = (float) (dryR + y[1]);
                }
                else
                    left[i] = (float) (dryL + 0.5 * (y[0] + y[1]));
            }

            if (amount <= 0.0f && ! wet.isSmoothing())
            {
                clear(); // exactly dry from here on
                running = false;
                return;
            }
        }
    }
};

juce::StringArray GuitarReverb::typeNames() { return { "Spring", "Room", "Plate", "Hall" }; }

GuitarReverb::GuitarReverb() : impl (std::make_unique<Impl>()) {}
GuitarReverb::~GuitarReverb() = default;

void GuitarReverb::prepare (double sampleRate, int)
{
    auto& r = *impl;
    r.fs = sampleRate;
    r.fdn.prepare (sampleRate, 16, 2.0);
    for (size_t ch = 0; ch < 2; ++ch)
    {
        r.diffusers[ch].prepare (sampleRate, 4, 2.0);
        r.diffusers[ch].setSize (ch == 0 ? 0.53 : 0.61);
    }
    for (int i = 0; i < kSprings; ++i)
        r.springs[(size_t) i].prepare (sampleRate, i);
    for (size_t ch = 0; ch < 2; ++ch)
    {
        r.bloom[ch].prepare (sampleRate, ch == 0 ? 0x1f2e3d4cu : 0x7a6b5c4du);
        r.convIn[ch].prepare (sampleRate);
        r.convOut[ch].prepare (sampleRate);
    }
    int size = 16;
    while (size < (int) (0.05 * sampleRate))
        size <<= 1;
    for (auto& p : r.preDelay)
        p.assign ((size_t) size, 0.0);
    r.preMask = size - 1;
    r.wet.prepare (sampleRate, 30.0);
    r.fade.prepare (sampleRate, 20.0);
    r.prepared = true;
    reset();
}

void GuitarReverb::reset() noexcept
{
    auto& r = *impl;
    if (! r.prepared)
        return;
    r.clear();
    r.type = r.wantedType;
    r.configure();
    r.wet.setCurrent (r.wetTarget());
    r.fade.setCurrent (1.0);
    r.running = r.amount > 0.0f;
}

void GuitarReverb::setType (Type type) noexcept { impl->wantedType = type; }
void GuitarReverb::setAmount (float knob) noexcept { impl->amount = knob; }

void GuitarReverb::setDecay (float decay01) noexcept
{
    impl->dirty = impl->dirty || impl->decay != decay01;
    impl->decay = decay01;
}

void GuitarReverb::setTone (float tone01) noexcept
{
    impl->dirty = impl->dirty || impl->tone != tone01;
    impl->tone = tone01;
}

void GuitarReverb::process (float* left, float* right, int numSamples) noexcept { impl->process (left, right, numSamples); }
} // namespace ofx::rig
