// Officina Vocoder - carrier synthesiser: 8 MIDI voices + 8 fixed-pitch voices, band-limited (PolyBLEP) oscillators. GPLv3.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace ofx::vocoder
{
class CarrierSynth
{
public:
    static constexpr int kMidiVoices = 8, kFixed = 8, kTotal = kMidiVoices + kFixed, kUnison = 7;

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        attack = 1.0f - std::exp (-1.0f / (0.003f * (float) fs));
        release = 1.0f - std::exp (-1.0f / (0.04f * (float) fs));
        uint32_t s = 12345u;
        for (auto& v : voices)
        {
            v = {};
            for (auto& ph : v.phase)
            {
                s = s * 1664525u + 1013904223u;
                ph = (double) (s >> 8) / 16777216.0;
            }
        }
        age = 0;
    }

    /** Silences all voices (envelopes and gates); phases and increments are kept. */
    void reset() noexcept
    {
        for (auto& v : voices)
        {
            v.env = 0.0f;
            v.gate = false;
        }
    }

    void setParams (int waveform, double tuneSemitones, double detuneCents, double pulseDuty) noexcept
    {
        wave = waveform;
        tune = tuneSemitones;
        detune = detuneCents;
        duty = std::clamp (pulseDuty, 0.02, 0.5);
    }

    /** Fixed pitches (MIDI note numbers, 0 = off) sound only while no MIDI key is held. */
    void setFixed (const int* notes) noexcept
    {
        const bool held = anyHeld();
        for (int k = 0; k < kFixed; ++k)
        {
            auto& v = voices[(size_t) kMidiVoices + (size_t) k];
            v.note = notes[k];
            v.gate = ! held && notes[k] > 0;
        }
    }

    void noteOn (int note, float velocity) noexcept
    {
        int idx = -1;
        for (int i = 0; i < kMidiVoices && idx < 0; ++i)
            if (voices[(size_t) i].gate && voices[(size_t) i].note == note)
                idx = i;
        for (int i = 0; i < kMidiVoices && idx < 0; ++i)
            if (! voices[(size_t) i].gate && voices[(size_t) i].env < 1.0e-3f)
                idx = i;
        if (idx < 0)
        {
            idx = 0;
            for (int i = 1; i < kMidiVoices; ++i)
                if (voices[(size_t) i].age < voices[(size_t) idx].age)
                    idx = i;
        }
        auto& v = voices[(size_t) idx];
        v.note = note;
        v.gate = true;
        v.vel = 0.4f + 0.6f * velocity;
        v.age = ++age;
        for (int k = 0; k < kFixed; ++k)
            voices[(size_t) kMidiVoices + (size_t) k].gate = false;
    }

    void noteOff (int note) noexcept
    {
        for (int i = 0; i < kMidiVoices; ++i)
            if (voices[(size_t) i].gate && voices[(size_t) i].note == note)
                voices[(size_t) i].gate = false;
    }

    void allNotesOff() noexcept
    {
        for (int i = 0; i < kMidiVoices; ++i)
            voices[(size_t) i].gate = false;
    }

    bool anyHeld() const noexcept
    {
        for (int i = 0; i < kMidiVoices; ++i)
            if (voices[(size_t) i].gate)
                return true;
        return false;
    }

    /** Call once per block after the parameters / note events: recomputes the oscillator increments. */
    void updateBlock() noexcept
    {
        for (auto& v : voices)
        {
            const double f = 440.0 * std::pow (2.0, (v.note - 69 + tune) / 12.0);
            for (int j = 0; j < kUnison; ++j)
            {
                static const double spread[kUnison] = { -1.0, -0.6, -0.3, 0.0, 0.3, 0.6, 1.0 };
                const double fj = f * std::pow (2.0, spread[j] * detune / 1200.0);
                v.inc[j] = std::clamp (fj / fs, 1.0e-5, 0.45);
            }
        }
    }

    float process() noexcept
    {
        float sum = 0.0f;
        const int count = wave == 3 ? kUnison : 1;
        const float norm = wave == 3 ? 0.14f : 0.22f;
        for (auto& v : voices)
        {
            const float target = v.gate ? 1.0f : 0.0f;
            if (! v.gate && v.env < 1.0e-5f)
            {
                v.env = 0.0f;
                continue;
            }
            v.env += (target - v.env) * (v.gate ? attack : release);
            float o = 0.0f;
            const int first = wave == 3 ? 0 : kUnison / 2;
            for (int j = first; j < first + count; ++j)
            {
                double& p = v.phase[j];
                const double dt = v.inc[j];
                p += dt;
                p -= std::floor (p);
                switch (wave)
                {
                    case 1: o += (float) pulse (p, dt, 0.5); break;
                    case 2: o += (float) pulse (p, dt, duty); break;
                    default: o += (float) (2.0 * p - 1.0 - blep (p, dt)); break;
                }
            }
            sum += o * norm * v.env * v.vel;
        }
        return sum;
    }

private:
    struct Voice
    {
        double phase[kUnison] = {}, inc[kUnison] = {};
        float env = 0.0f, vel = 1.0f;
        bool gate = false;
        int note = 0;
        uint32_t age = 0;
    };

    static double blep (double t, double dt) noexcept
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

    static double pulse (double p, double dt, double width) noexcept
    {
        double q = p + 1.0 - width;
        q -= std::floor (q);
        return (p < width ? 1.0 : -1.0) + blep (p, dt) - blep (q, dt);
    }

    double fs = 44100.0, tune = 0.0, detune = 15.0, duty = 0.25;
    float attack = 0.01f, release = 0.001f;
    int wave = 0;
    uint32_t age = 0;
    Voice voices[kTotal];
};
} // namespace ofx::vocoder
