// OfficinaFX Rig Chain - guitar synth. GPLv3.
#pragma once

#include "../../Octaver/src/NoteFollower.h"
#include "DrivePedals2.h"

#include <ofx/dsp/PolyPitchDetector.h>
#include <ofx/dsp/SvfFilter.h>

#include <array>
#include <cstdint>
#include <memory>

namespace ofx::rigchain
{
namespace synth
{
enum Wave { Sine = 0, Triangle, Saw, Square, Pulse, Organ, Bell, Breath, kNumWaves };

inline double sine (double cycles) noexcept
{
    static const auto table = []
    {
        std::array<float, 4097> t {};
        for (size_t i = 0; i < t.size(); ++i)
            t[i] = (float) std::sin (juce::MathConstants<double>::twoPi * (double) i / 4096.0);
        return t;
    }();
    const double x = (cycles - std::floor (cycles)) * 4096.0;
    const int i = (int) x;
    return table[(size_t) i] + (x - i) * (table[(size_t) i + 1] - table[(size_t) i]);
}

inline double wrap (double p) noexcept { return p - std::floor (p); }

/** Residual of a band limited step of height 2 (polyBLEP). */
inline double blep (double t, double dt) noexcept
{
    if (t < dt)
    {
        t /= dt;
        return t + t - t * t - 1.0;
    }
    if (t > 1.0 - dt)
    {
        t = (t - 1.0) / dt;
        return t * t + t + t + 1.0;
    }
    return 0.0;
}

/** Its integral, for a corner (a step of the slope) of 2 per sample. */
inline double blamp (double t, double dt) noexcept
{
    if (t < dt)
    {
        t = 1.0 - t / dt;
        return t * t * t / 3.0;
    }
    if (t > 1.0 - dt)
    {
        t = (t - 1.0) / dt + 1.0;
        return t * t * t / 3.0;
    }
    return 0.0;
}

inline double saw (double p, double dt) noexcept { return 2.0 * p - 1.0 - blep (p, dt); }

/** +-1 with the given width, without its constant part. */
inline double pulse (double p, double dt, double width) noexcept
{
    return (p < width ? 1.0 : -1.0) + blep (p, dt) - blep (wrap (p - width), dt) - (2.0 * width - 1.0);
}

/** A gentle wave folder, h = 0..1. At the peaks the folded curve is flat, so corners there stay smooth. */
inline double fold (double x, double h) noexcept { return x + h * (sine (0.75 * x) - x); }

/** One sample of a wave at phase p (dt = cycles per sample, h = shape, m = modulator phase of the bell),
    before its level is evened out. Breath is made apart. */
inline double raw (int wave, double p, double dt, double h, double m) noexcept
{
    switch (wave)
    {
        case Sine: return fold (sine (p), h);
        case Triangle:
        {
            const double t = p < 0.5 ? 4.0 * p - 1.0 : 3.0 - 4.0 * p;
            return fold (t + 4.0 * dt * (blamp (p, dt) - blamp (wrap (p - 0.5), dt)), h);
        }
        case Saw: // a second saw, taken away: its phase moves with the shape
            return saw (p, dt) - std::min (1.0, 4.0 * h) * saw (wrap (p + 0.1 + 0.4 * h), dt);
        case Square: return pulse (p, dt, 0.5 + 0.4 * h);
        case Pulse: return pulse (p, dt, 0.25 - 0.2 * h);
        case Organ: // drawbars 1 2 3 4 6 8: the shape opens the upper ones
        {
            static constexpr int number[6] = { 1, 2, 3, 4, 6, 8 };
            static constexpr double level[6] = { 1.0, 1.0, 0.8, 0.65, 0.5, 0.4 };
            double y = sine (p);
            for (int i = 1; i < 6; ++i)
                if (number[i] * dt < 0.45)
                    y += (0.25 + 0.75 * h) * level[i] * sine (number[i] * p);
            return y;
        }
        case Bell:
        {
            // never a plain sine, nor so deep that the note itself vanishes (index 2.4); the index is held down where its side bands would pass half the sample rate
            const double index = std::min (0.8 + 1.1 * h, std::max (0.0, (0.5 / dt - 1.0) / 3.5 - 3.5));
            return sine (p + index / juce::MathConstants<double>::twoPi * sine (m));
        }
        default: return 0.0;
    }
}

/** One oscillator: phase, the bell's modulator and the noise filter of the breath. */
struct Osc
{
    double phase = 0.0, mod = 0.0, noiseGain = 0.0;
    std::uint32_t seed = 1;
    dsp::SvfFilter band;

    void reset (std::uint32_t s) noexcept
    {
        phase = mod = 0.0;
        seed = s;
        band.reset();
    }
    void advance (double dt) noexcept
    {
        phase = wrap (phase + dt);
        mod = wrap (mod + 3.5 * dt);
    }
    double noise() noexcept
    {
        seed ^= seed << 13;
        seed ^= seed >> 17;
        seed ^= seed << 5;
        return (double) seed / 2147483648.0 - 1.0;
    }
};

/** Low pass for the 2x oscillators: nothing above half the output rate comes back as an alias. */
class Decimator
{
public:
    static constexpr int kTaps = 96;

    void prepare() noexcept
    {
        const auto bessel = [] (double x)
        {
            double sum = 1.0, term = 1.0;
            for (int k = 1; k < 30; ++k)
            {
                term *= (x / (2.0 * k)) * (x / (2.0 * k));
                sum += term;
            }
            return sum;
        };
        constexpr double cutoff = 0.225, beta = 7.0; // cycles per input sample
        double total = 0.0;
        for (int i = 0; i < kTaps; ++i)
        {
            const double t = i - 0.5 * (kTaps - 1), r = 2.0 * i / (kTaps - 1) - 1.0;
            const double h = std::sin (juce::MathConstants<double>::twoPi * cutoff * t) / (juce::MathConstants<double>::pi * t)
                             * bessel (beta * std::sqrt (1.0 - r * r)) / bessel (beta);
            taps[i] = (float) h;
            total += h;
        }
        for (auto& h : taps)
            h = (float) (h / total);
        reset();
    }
    void reset() noexcept
    {
        std::fill (std::begin (history), std::end (history), 0.0f);
        at = 0;
    }
    /** Two samples in, one out. */
    double process (double a, double b) noexcept
    {
        push (a);
        push (b);
        const float* h = history + at;
        float y = 0.0f;
        for (int i = 0; i < kTaps / 2; ++i)
            y += taps[i] * (h[i] + h[kTaps - 1 - i]);
        return y;
    }

private:
    void push (double x) noexcept
    {
        history[at] = history[at + kTaps] = (float) x;
        at = at + 1 == kTaps ? 0 : at + 1;
    }
    float taps[kTaps] = {}, history[2 * kTaps] = {};
    int at = 0;
};
} // namespace synth

/** Where the Poly mode gets its notes from (replaced by a scripted one in the tests). */
struct PolyTracker
{
    using Event = dsp::PolyPitchDetector::NoteEvent;
    using Notes = dsp::PolyPitchDetector::Notes;
    virtual ~PolyTracker() = default;
    virtual void prepare (double sampleRate, bool bass) = 0;
    virtual void reset() = 0;
    virtual void push (float sample) = 0;
    virtual bool pop (Event&) = 0;
    virtual Notes notes() const = 0;
};

/** The polyphonic detector of the suite, with a short look ahead. */
class DetectorTracker : public PolyTracker
{
public:
    void prepare (double sampleRate, bool bass) override
    {
        dsp::PolyPitchDetector::Config config;
        config.instrument = bass ? dsp::PolyPitchDetector::Instrument::Bass : dsp::PolyPitchDetector::Instrument::Guitar;
        config.maxNotes = bass ? 4 : 6;
        config.lookAheadSeconds = bass ? 0.04 : 0.03;
        detector.prepare (sampleRate, config);
    }
    void reset() override { detector.reset(); }
    void push (float sample) override { detector.push (&sample, 1); }
    bool pop (Event& e) override { return detector.popEvent (e); }
    Notes notes() const override { return detector.notes(); }

private:
    dsp::PolyPitchDetector detector;
};

/** Band limited oscillators that follow one note (Mono) or up to six (Poly): per note the voice and
    the octave above it (each as two detuned copies, one per side) and a sub octave, shaped by an
    envelope and a filter. */
class GuitarSynthPedal : public Pedal
{
public:
    static constexpr int kVoices = 6;

    /** Before prepare(): other sources of notes for Guitar and Bass. */
    void setTrackers (std::unique_ptr<PolyTracker> guitar, std::unique_ptr<PolyTracker> bass)
    {
        trackers[0] = std::move (guitar);
        trackers[1] = std::move (bass);
    }
    /** The note of a voice that sounds (-1 = silent), for the tests. */
    int getVoiceNote (int i) const noexcept { return voices[(size_t) i].active ? voices[(size_t) i].note : -1; }
    bool isVoiceHeld (int i) const noexcept { return voices[(size_t) i].active && voices[(size_t) i].gate; }

    void prepare (double sampleRate, int) override
    {
        fs = sampleRate;
        oversampling = fs < 80000.0 ? 2 : 1;
        for (int i = 0; i < 2; ++i)
        {
            // bass: down to the low B of five strings; guitar: the D below its low E
            followers[i].prepare (fs, i == 1 ? 27.5 : 70.0);
            if (trackers[i] == nullptr)
                trackers[i] = std::make_unique<DetectorTracker>();
            trackers[i]->prepare (fs, i == 1);
        }
        for (auto& v : voices)
        {
            for (auto& channel : v.filter)
                for (auto& f : channel)
                    f.prepare (fs * oversampling);
            for (auto& o : v.osc)
                o.band.prepare (fs * oversampling);
        }
        for (auto& d : polyDecimator)
            d.prepare();
        follower.set (fs, 0.005, 0.080);
        gateFollower.set (fs, 0.002, 0.030);
        for (auto& channel : filter)
            for (auto& f : channel)
                f.prepare (fs);
        for (auto& o : osc)
            o.band.prepare (fs * oversampling);
        for (auto& d : decimator)
            d.prepare();
        for (auto* k : knobs())
            k->prepare (fs);

        // every wave at the level of the square (RMS 1), whatever its shape
        for (int w = 0; w < synth::Breath; ++w)
            for (int s = 0; s < kShapes; ++s)
            {
                double sum = 0.0, mod = 0.0;
                constexpr int n = 2048;
                for (int i = 0; i < n; ++i)
                {
                    mod = synth::wrap (i * 3.5 / n);
                    const double y = synth::raw (w, (i + 0.5) / n, 1.0e-6, s / (kShapes - 1.0), mod);
                    sum += y * y;
                }
                level[w][s] = w == synth::Bell ? std::sqrt (2.0) : 1.0 / std::sqrt (std::max (1.0e-3, sum / n));
            }
        reset();
    }

    void reset() override
    {
        for (int i = 0; i < 2; ++i)
        {
            followers[i].reset();
            if (trackers[i] != nullptr)
                trackers[i]->reset();
        }
        resetPoly();
        share = 1.0;
        follower.reset();
        gateFollower.reset();
        for (auto& channel : filter)
            for (auto& f : channel)
                f.reset();
        for (int i = 0; i < kOscs; ++i)
            osc[i].reset (0x9e3779b9u + 7919u * (std::uint32_t) i);
        for (auto& d : decimator)
            d.reset();
        for (auto* k : knobs())
            k->reset();
        hz = 0.0;
        logHz = 0.0;
        gate = false;
        attackRamp = follow = held = lfoPhase = 0.0;
        waveFade = subFade = 1.0;
        counter = 0;
        first = true;
    }

    void setKnobs (const float* k, const dsp::HostTempo&) override
    {
        const auto& info = pedalInfo (GuitarSynth);
        const auto value = [&] (int i) { return (double) knobValue (info.knobs[i], k[i]); };
        sub.set (k[0]);
        octave.set (k[1]);
        voice.set (k[2]);
        cutoff.set (std::log2 (value (3)));
        sens.set (k[4]);
        mix.set (k[5]);
        detune.set (k[6]);
        shape.set (k[7]);
        resonance.set (k[8]);
        attackStep = 1.0 / (0.001 * value (9) * fs);
        sustain.set (k[10]);
        releaseFactor = std::pow (0.001, 1.0 / (0.001 * value (11) * fs));
        const double glide = 0.001 * value (12);
        glideFactor = glide < 0.001 ? 1.0 : 1.0 - std::exp (-3.0 / (glide * fs));
        lfoStep = value (13) / fs;
        const int wave = stepIndex (info.knobs[15], k[15]), below = stepIndex (info.knobs[16], k[16]);
        const int type = stepIndex (info.knobs[17], k[17]), target = stepIndex (info.knobs[18], k[18]);
        const int newInput = stepIndex (info.knobs[20], k[20]);
        polyTarget = stepIndex (info.knobs[19], k[19]) == 1 ? 1.0 : 0.0;
        if (first)
        {
            input = newInput;
            polyMix = polyTarget;
        }
        else if (newInput != input)
        {
            input = newInput;
            followers[input].reset();
            trackers[input]->reset();
            for (auto& v : voices)
                v.gate = false;
        }
        for (int i = 0; i < 4; ++i)
        {
            filterWeight[i].set (i == type ? 1.0 : 0.0);
            lfoWeight[i].set (i == target ? (double) k[14] : 0.0);
        }
        // a new wave is cross faded in; a change during a fade waits for its end
        static constexpr int subWaves[4] = { synth::Sine, synth::Triangle, synth::Saw, synth::Square };
        const auto change = [this] (int wanted, int& from, int& to, double& fade)
        {
            if (first)
                from = to = wanted;
            else if (fade >= 1.0 && wanted != to)
            {
                from = to;
                to = wanted;
                fade = 0.0;
            }
        };
        change (wave, waveFrom, waveTo, waveFade);
        change (subWaves[below], subFrom, subTo, subFade);
        first = false;
    }

    void process (float* l, float* r, int n) override
    {
        const double fadeStep = 1.0 / (0.020 * fs), heldFactor = std::exp (-1.0 / (20.0 * fs));
        const double modeStep = 1.0 / (0.030 * fs), ampFollow = 1.0 - std::exp (-1.0 / (0.003 * fs));
        for (int i = 0; i < n; ++i)
        {
            const double in = 0.5 * ((double) l[i] + r[i]);
            const double e = follower.next (std::abs (in)), g = gateFollower.next (std::abs (in));
            if (polyMix != polyTarget) // the engine that was idle starts afresh, then they cross fade
            {
                if (polyMix <= 0.0)
                {
                    trackers[input]->reset();
                    resetPoly();
                }
                else if (polyMix >= 1.0)
                    resetMono();
                polyMix = polyTarget > polyMix ? std::min (polyTarget, polyMix + modeStep) : std::max (polyTarget, polyMix - modeStep);
            }
            const bool mono = polyMix < 1.0, poly = polyMix > 0.0;
            if (mono)
                track (in, e, g);
            if (poly)
                trackNotes (in, e, g);

            if (hz > 0.0)
                logHz += glideFactor * (std::log2 (hz) - logHz);
            double weight[4];
            for (int t = 0; t < 4; ++t)
                weight[t] = lfoWeight[t].next(); // pitch, filter, shape, volume
            lfoPhase = synth::wrap (lfoPhase + lfoStep);
            const double lfo = synth::sine (lfoPhase);

            // envelope: the picking, or with Sustain a steady level while the note lasts
            held = gate ? std::max (e, held * heldFactor) : held;
            const double s = sustain.next(), wanted = gate ? e + s * (held - e) : 0.0;
            follow = std::max (wanted, follow * releaseFactor);
            if (gate)
                attackRamp = std::min (1.0, attackRamp + attackStep);
            else if (follow < 1.0e-5)
                attackRamp = follow = held = 0.0;
            const double amp = attackRamp * follow;

            const double f = hz > 0.0 ? std::pow (2.0, logHz + weight[0] * lfo / 6.0) : 0.0; // up to +-2 semitones
            const double h = juce::jlimit (0.0, 1.0, shape.next() + 0.5 * weight[2] * lfo);
            const double d = detune.next(), ratio = d > 0.0 ? std::pow (2.0, 25.0 * d / 1200.0) : 1.0;
            const double sv = sub.next(), ov = octave.next(), vv = voice.next();
            if (d <= 0.0) // no detune: the two sides come together again, without a jump
                for (int o : { 0, 2 })
                {
                    const double apart = synth::wrap (osc[o].phase - osc[o + 1].phase + 0.5) - 0.5;
                    osc[o + 1].phase = synth::wrap (osc[o + 1].phase + juce::jlimit (-1.0e-4, 1.0e-4, apart));
                }

            const double base = f / (fs * oversampling);
            const double dt[kOscs] = { std::min (0.45, base / ratio), std::min (0.45, base * ratio),
                                       std::min (0.45, 2.0 * base / ratio), std::min (0.45, 2.0 * base * ratio),
                                       std::min (0.45, 0.5 * base) };
            const double q = 0.5 * std::pow (24.0, resonance.next());
            const double logCutoff = cutoff.next(), sensitivity = sens.next();
            if (poly && polyCounter == 0)
                setVoiceFilters (logCutoff, sensitivity, weight[1] * lfo, q, h);
            polyCounter = (polyCounter + 1) & 15;
            if (counter == 0 && mono)
            {
                const double x = juce::jlimit (0.0, 1.0, (levelDb (e) + 40.0) / 30.0);
                const double fc = juce::jlimit (30.0, 0.4 * fs, std::pow (2.0, logCutoff + 3.0 * sensitivity * x + 2.0 * weight[1] * lfo));
                for (auto& channel : filter)
                {
                    channel[0].set (dsp::SvfFilter::Mode::LowPass, fc, q);
                    channel[1].set (dsp::SvfFilter::Mode::LowPass, fc, 0.707);
                    channel[2].set (dsp::SvfFilter::Mode::BandPass, fc, q);
                    channel[3].set (dsp::SvfFilter::Mode::HighPass, fc, q);
                }
                if (waveTo == synth::Breath || waveFrom == synth::Breath)
                {
                    const double breathQ = 30.0 - 22.0 * h, rate = fs * oversampling;
                    for (int o = 0; o < 4; ++o)
                        if (const double centre = dt[o] * rate; centre > 0.0)
                        {
                            osc[o].band.set (dsp::SvfFilter::Mode::BandPass, centre, breathQ);
                            osc[o].noiseGain = std::sqrt (3.0 * breathQ * rate / (juce::MathConstants<double>::pi * centre));
                        }
                }
            }
            counter = (counter + 1) & 7;

            double out[2][2] = {};
            if (mono && f > 0.0)
                for (int step = 0; step < oversampling; ++step)
                {
                    for (int o = 0; o < kOscs; ++o)
                        osc[o].advance (dt[o]);
                    const double below = sv > 0.0 ? sv * blend (osc[4], dt[4], 0.0, subFrom, subTo, subFade) : 0.0;
                    for (int c = 0; c < 2; ++c)
                    {
                        double y = below;
                        // with no detune both sides are the same
                        if (c == 1 && d <= 0.0 && osc[0].phase == osc[1].phase && osc[2].phase == osc[3].phase
                            && waveTo != synth::Breath && waveFrom != synth::Breath)
                        {
                            out[1][step] = out[0][step];
                            continue;
                        }
                        if (vv > 0.0)
                            y += vv * blend (osc[c], dt[c], h, waveFrom, waveTo, waveFade);
                        if (ov > 0.0)
                            y += ov * blend (osc[c + 2], dt[c + 2], h, waveFrom, waveTo, waveFade);
                        out[c][step] = y;
                    }
                }
            double w[4];
            for (int t = 0; t < 4; ++t)
                w[t] = filterWeight[t].next();

            double chord[2][2] = {};
            if (poly)
            {
                const double hold = sustain.value(), bend = weight[0] * lfo / 6.0;
                const double norm = 1.0 / (1.0 + 0.5 * (sv + ov + vv));
                for (auto& v : voices)
                {
                    if (! v.active)
                        continue;
                    const double ev = share * v.level;
                    if (v.gate)
                    {
                        v.held = std::max (ev, v.held * heldFactor);
                        v.ramp = std::min (1.0, v.ramp + attackStep);
                    }
                    v.follow = std::max (v.gate ? ev + hold * (v.held - ev) : 0.0, v.follow * releaseFactor);
                    v.envelope = ev;
                    v.amp += ampFollow * (v.ramp * v.follow - v.amp);
                    if (! v.gate && v.follow < 1.0e-5 && v.amp < 1.0e-5)
                    {
                        v.active = false;
                        continue;
                    }
                    v.logHz += glideFactor * (std::log2 (v.hz) - v.logHz);
                    render (v, std::pow (2.0, v.logHz + bend), h, d, ratio, sv, ov, vv, v.amp * norm, w, chord);
                }
            }
            waveFade = std::min (1.0, waveFade + fadeStep);
            subFade = std::min (1.0, subFade + fadeStep);
            const double gain = amp / (1.0 + 0.5 * (sv + ov + vv));
            const double volume = 1.0 - weight[3] * (0.5 + 0.5 * lfo);
            const double comp = q > 2.0 ? std::sqrt (2.0 / q) : 1.0; // strong resonances are kept in check
            double dry, wet;
            // both at full level in the middle: between notes only the dry signal is there
            const double m = mix.next();
            dry = std::min (1.0, 2.0 - 2.0 * m);
            wet = std::min (1.0, 2.0 * m);
            float* io[2] = { l, r };
            for (int c = 0; c < 2; ++c)
            {
                double chordOut = 0.0;
                if (poly)
                    chordOut = oversampling == 2 ? polyDecimator[c].process (chord[c][0], chord[c][1]) : chord[c][0];
                if (! mono)
                {
                    io[c][i] = (float) (dry * io[c][i] + wet * 1.5 * volume * comp * chordOut);
                    continue;
                }
                const double x = gain * (oversampling == 2 ? decimator[c].process (out[c][0], out[c][1]) : out[c][0]);
                const double low = filter[c][0].process (x);
                const double y = w[0] * low + w[1] * filter[c][1].process (low) + w[2] * filter[c][2].process (x)
                                 + w[3] * filter[c][3].process (x);
                io[c][i] = (float) (dry * io[c][i] + wet * 1.5 * volume * comp * (poly ? y + polyMix * (chordOut - y) : y));
            }
        }
    }

private:
    static constexpr int kOscs = 5, kShapes = 17; ///< voice L, R, octave L, R, sub

    struct Voice
    {
        bool active = false, gate = false;
        int note = -1;
        double hz = 0.0, logHz = 0.0, level = 0.0, envelope = 0.0, held = 0.0, follow = 0.0, ramp = 0.0, amp = 0.0;
        synth::Osc osc[kOscs];
        dsp::SvfFilter filter[2][4];
    };

    void resetPoly() noexcept
    {
        std::uint32_t seed = 0x51f15eedu;
        for (auto& v : voices)
        {
            v.active = v.gate = false;
            v.note = -1;
            v.hz = v.logHz = v.level = v.envelope = v.held = v.follow = v.ramp = v.amp = 0.0;
            for (auto& o : v.osc)
                o.reset (seed += 104729u);
            for (auto& channel : v.filter)
                for (auto& f : channel)
                    f.reset();
        }
        for (auto& d : polyDecimator)
            d.reset();
        polyCounter = 0;
    }

    void resetMono() noexcept
    {
        followers[input].reset();
        hz = 0.0;
        gate = false;
        attackRamp = follow = held = 0.0;
        for (auto& channel : filter)
            for (auto& f : channel)
                f.reset();
        for (auto& d : decimator)
            d.reset();
    }

    static double noteHz (int note) noexcept { return 440.0 * std::pow (2.0, (note - 69) / 12.0); }

    /** A voice for a new note: the one that already plays it, else a silent one, else the quietest that
        is being released, else the quietest. Only a voice taken over while it sounds glides. */
    void startNote (const PolyTracker::Event& event) noexcept
    {
        const int count = input == 1 ? 4 : kVoices;
        Voice* chosen = nullptr;
        for (auto& v : voices)
            if (v.active && v.note == event.note)
                chosen = &v;
        for (int i = 0; i < count && chosen == nullptr; ++i)
            if (! voices[(size_t) i].active)
                chosen = &voices[(size_t) i];
        if (chosen == nullptr)
        {
            chosen = voices.data();
            for (int i = 1; i < count; ++i)
            {
                auto& v = voices[(size_t) i];
                if (v.gate != chosen->gate ? ! v.gate : v.follow < chosen->follow)
                    chosen = &v;
            }
        }
        auto& v = *chosen;
        double heard = 0.05 + 0.25 * event.velocity, target = noteHz (event.note);
        for (const auto& n : trackers[input]->notes())
            if (n.note == event.note)
            {
                heard = n.level;
                target = n.hz > 0.0f ? (double) n.hz : target;
            }
        if (! v.active)
        {
            v.logHz = std::log2 (target);
            v.follow = v.ramp = v.amp = 0.0;
            for (auto& channel : v.filter)
                for (auto& f : channel)
                    f.reset();
        }
        v.active = v.gate = true;
        v.note = event.note;
        v.hz = target;
        v.level = heard;
        v.held = 0.0;
        newNotes = true;
    }

    /** Events of the tracker, and every 32 samples the levels and pitches of the notes it hears. */
    void trackNotes (double in, double e, double g) noexcept
    {
        auto& tracker = *trackers[input];
        tracker.push ((float) (std::isfinite (in) ? in : 0.0));
        bool alone = true;
        for (const auto& v : voices)
            alone = alone && ! (v.active && v.gate);
        newNotes = false;
        for (PolyTracker::Event event; tracker.pop (event);)
        {
            if (event.on)
                startNote (event);
            else
                for (auto& v : voices)
                    if (v.note == event.note)
                        v.gate = false;
        }
        if (g < 0.0013) // as in Mono: silence ends everything
            for (auto& v : voices)
                v.gate = false;
        if (! newNotes && polyCounter != 0)
            return;
        double sum = 0.0;
        for (auto& v : voices)
        {
            if (! v.gate)
                continue;
            for (const auto& n : tracker.notes())
                if (n.note == v.note)
                {
                    v.level = n.level;
                    if (n.hz > 0.0f)
                        v.hz = n.hz;
                }
            sum += v.level * v.level;
        }
        if (sum <= 1.0e-10)
            return;
        // the levels of the notes share the level of the input: one note sounds as in Mono, a chord as loud
        const double wanted = juce::jlimit (0.25, 4.0, e / std::sqrt (sum));
        share = newNotes && alone ? wanted : share + (1.0 - std::exp (-32.0 / (0.150 * fs))) * (wanted - share);
    }

    void setVoiceFilters (double logCutoff, double sensitivity, double sweep, double q, double h) noexcept
    {
        for (auto& v : voices)
        {
            if (! v.active)
                continue;
            const double x = juce::jlimit (0.0, 1.0, (levelDb (v.envelope) + 40.0) / 30.0);
            const double fc = juce::jlimit (30.0, 0.4 * fs, std::pow (2.0, logCutoff + 3.0 * sensitivity * x + 2.0 * sweep));
            for (auto& channel : v.filter)
            {
                channel[0].set (dsp::SvfFilter::Mode::LowPass, fc, q);
                channel[1].set (dsp::SvfFilter::Mode::LowPass, fc, 0.707);
                channel[2].set (dsp::SvfFilter::Mode::BandPass, fc, q);
                channel[3].set (dsp::SvfFilter::Mode::HighPass, fc, q);
            }
            if (waveTo == synth::Breath || waveFrom == synth::Breath)
            {
                const double breathQ = 30.0 - 22.0 * h, rate = fs * oversampling;
                const double base = std::pow (2.0, v.logHz);
                for (int o = 0; o < 4; ++o)
                {
                    const double centre = std::min (0.45 * rate, (o < 2 ? 1.0 : 2.0) * base);
                    v.osc[o].band.set (dsp::SvfFilter::Mode::BandPass, centre, breathQ);
                    v.osc[o].noiseGain = std::sqrt (3.0 * breathQ * rate / (juce::MathConstants<double>::pi * centre));
                }
            }
        }
    }

    /** One output sample (at the oscillator rate) of a voice of the chord, filtered and added to `sum`. */
    void render (Voice& v, double f, double h, double d, double ratio, double sv, double ov, double vv, double gain,
                 const double* w, double (&sum)[2][2]) noexcept
    {
        if (d <= 0.0)
            for (int o : { 0, 2 })
            {
                const double apart = synth::wrap (v.osc[o].phase - v.osc[o + 1].phase + 0.5) - 0.5;
                v.osc[o + 1].phase = synth::wrap (v.osc[o + 1].phase + juce::jlimit (-1.0e-4, 1.0e-4, apart));
            }
        const double base = f / (fs * oversampling);
        const double dt[kOscs] = { std::min (0.45, base / ratio), std::min (0.45, base * ratio), std::min (0.45, 2.0 * base / ratio),
                                   std::min (0.45, 2.0 * base * ratio), std::min (0.45, 0.5 * base) };
        for (int step = 0; step < oversampling; ++step)
        {
            for (int o = 0; o < kOscs; ++o)
                v.osc[o].advance (dt[o]);
            const double below = sv > 0.0 ? sv * blend (v.osc[4], dt[4], 0.0, subFrom, subTo, subFade) : 0.0;
            double side[2];
            for (int c = 0; c < 2; ++c)
            {
                double y = below;
                if (c == 1 && d <= 0.0 && v.osc[0].phase == v.osc[1].phase && v.osc[2].phase == v.osc[3].phase
                    && waveTo != synth::Breath && waveFrom != synth::Breath)
                {
                    side[1] = side[0];
                    continue;
                }
                if (vv > 0.0)
                    y += vv * blend (v.osc[c], dt[c], h, waveFrom, waveTo, waveFade);
                if (ov > 0.0)
                    y += ov * blend (v.osc[c + 2], dt[c + 2], h, waveFrom, waveTo, waveFade);
                side[c] = y;
            }
            for (int c = 0; c < 2; ++c)
            {
                auto& bank = v.filter[c];
                const double x = gain * side[c];
                double y = 0.0;
                if (w[0] > 0.0 || w[1] > 0.0)
                {
                    const double low = bank[0].process (x);
                    y = w[0] * low;
                    if (w[1] > 0.0)
                        y += w[1] * bank[1].process (low);
                }
                if (w[2] > 0.0)
                    y += w[2] * bank[2].process (x);
                if (w[3] > 0.0)
                    y += w[3] * bank[3].process (x);
                sum[c][step] += y;
            }
        }
    }

    /** Pitch and note on / off. A note starts when the follower has heard it, so no wrong one is played; the
        last pitch is kept while it dies away. */
    void track (double in, double e, double g) noexcept
    {
        auto& follower = followers[input];
        if (follower.push (in))
        {
            if (gate)
                hz = follower.hz();
            else if (g > 0.002)
            {
                gate = true;
                hz = follower.hz();
                if (attackRamp <= 0.0) // from silence: no glide from the note before
                {
                    logHz = std::log2 (hz);
                    held = e;
                }
            }
        }
        if (gate && g < 0.0013)
            gate = false;
    }

    /** A wave at its even level. */
    double wave (synth::Osc& o, int type, double dt, double h) noexcept
    {
        if (type == synth::Breath) // narrow band noise at the pitch over a soft sine
        {
            const double noisy = std::sqrt (0.5 + 0.4 * h);
            return std::sqrt (2.0 * (1.0 - noisy * noisy)) * synth::sine (o.phase) + noisy * o.noiseGain * o.band.process (o.noise());
        }
        const double at = h * (kShapes - 1);
        const int s = std::min ((int) at, kShapes - 2);
        return synth::raw (type, o.phase, dt, h, o.mod) * (level[type][s] + (at - s) * (level[type][s + 1] - level[type][s]));
    }
    double blend (synth::Osc& o, double dt, double h, int from, int to, double fade) noexcept
    {
        const double y = wave (o, to, dt, h);
        return fade >= 1.0 ? y : fade * y + (1.0 - fade) * wave (o, from, dt, h);
    }

    std::array<Knob*, 18> knobs() noexcept
    {
        return { &sub, &octave, &voice, &cutoff, &sens, &mix, &detune, &shape, &resonance, &sustain,
                 &filterWeight[0], &filterWeight[1], &filterWeight[2], &filterWeight[3], &lfoWeight[0], &lfoWeight[1], &lfoWeight[2], &lfoWeight[3] };
    }

    double fs = 44100.0, hz = 0.0, logHz = 0.0, attackRamp = 0.0, follow = 0.0, held = 0.0, lfoPhase = 0.0;
    double attackStep = 1.0, releaseFactor = 0.0, glideFactor = 1.0, lfoStep = 0.0, waveFade = 1.0, subFade = 1.0;
    double level[synth::Breath][kShapes] = {};
    int oversampling = 2, counter = 0, waveFrom = 0, waveTo = 0, subFrom = 0, subTo = 0;
    bool gate = false, first = true;
    follow::NoteFollower followers[2]; ///< guitar, bass
    std::unique_ptr<PolyTracker> trackers[2];
    std::array<Voice, kVoices> voices;
    synth::Decimator polyDecimator[2];
    double polyMix = 0.0, polyTarget = 0.0, share = 1.0;
    int input = 0, polyCounter = 0;
    bool newNotes = false;
    Follower follower, gateFollower;
    synth::Osc osc[kOscs];
    synth::Decimator decimator[2];
    dsp::SvfFilter filter[2][4];
    Knob sub, octave, voice, cutoff, sens, mix, detune, shape, resonance, sustain, filterWeight[4], lfoWeight[4];
};
} // namespace ofx::rigchain
