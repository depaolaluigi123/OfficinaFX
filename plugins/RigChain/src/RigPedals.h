// OfficinaFX Rig Chain - the neural model pedal (also used as the amp) and the reverb pedal. GPLv3.
#pragma once

#include "Pedal.h"
#include "TimePedals.h"

#include <ofx/rig/GuitarReverb.h>
#include <ofx/rig/KnobLaws.h>
#include <ofx/rig/NamSlot.h>
#include <ofx/rig/ToneStack.h>

namespace ofx::rigchain
{
/** Gain -> model -> tone stack -> level. The model slot belongs to the processor (one per place, with
    its file), which also prepares it: a pedal rebuilt while the chain runs never touches it then. */
class NamPedal : public Pedal
{
public:
    explicit NamPedal (rig::NamSlot& s) : slot (s) {}

    void prepare (double fs, int) override
    {
        gain.prepare (fs);
        level.prepare (fs);
        tone.prepare (fs);
        fresh = true;
    }
    void reset() override
    {
        slot.reset();
        gain.reset();
        level.reset();
        tone.reset();
        fresh = false;
    }
    void setKnobs (const float* k, const dsp::HostTempo&) override
    {
        gain.set (rig::bipolarGain (10.0f * k[0]));
        tone.setKnobs (10.0f * k[1], 10.0f * k[2], 10.0f * k[3]);
        level.set (rig::bipolarGain (10.0f * k[4]));
        if (fresh) // the history of the pedal that was here before is not ours
        {
            slot.reset();
            tone.reset();
            fresh = false;
        }
    }
    void process (float* l, float* r, int n) override
    {
        for (int i = 0; i < n; ++i)
        {
            const float g = (float) gain.next();
            l[i] *= g;
            r[i] *= g;
        }
        slot.process (l, r, n);
        tone.process (l, r, n);
        for (int i = 0; i < n; ++i)
        {
            const float g = (float) level.next();
            l[i] *= g;
            r[i] *= g;
        }
    }
    int latency() const override { return slot.getLatency(); }

private:
    rig::NamSlot& slot;
    rig::ToneStack tone;
    Knob gain, level;
    bool fresh = true;
};

/** The reverb types of ofx_rig's GuitarReverb plus the reverse tail; switching to and from the latter is
    cross faded. */
class ReverbPedal : public Pedal
{
public:
    static constexpr int kReverseType = 14;

    void prepare (double sampleRate, int maxBlock) override
    {
        reverb.prepare (sampleRate, maxBlock);
        reverse.prepare (sampleRate, maxBlock);
        step = 1.0 / (0.030 * sampleRate);
    }
    void reset() override
    {
        reverb.reset();
        reverse.reset();
        snap = true;
    }
    void setKnobs (const float* k, const dsp::HostTempo& tempo) override
    {
        using Type = rig::GuitarReverb::Type;
        static constexpr Type types[kReverseType] = { Type::Spring, Type::Room, Type::PlateBright, Type::Plate, Type::PlateWarm,
                                                      Type::PlateDark, Type::Hall, Type::Bloom, Type::Vintage, Type::Chamber,
                                                      Type::Ambience, Type::Church, Type::Gated, Type::NonLinear };
        const int index = stepIndex (pedalInfo (Reverb).knobs[0], k[0]);
        const bool backwards = index == kReverseType;
        // the one that comes in starts from silence
        if (! snap && backwards != wantReverse)
        {
            if (backwards && amount <= 0.0)
                reverse.reset();
            if (! backwards && amount >= 1.0)
                reverb.reset();
        }
        if (! backwards)
        {
            reverb.setType (types[index]);
            reverb.setDecay (k[1]);
            reverb.setTone (k[2]);
            reverb.setMix (k[3]);
        }
        const float tail[3] = { k[1], k[2], k[3] }; // Decay is its Time
        reverse.setKnobs (tail, tempo);
        if (snap)
        {
            reverb.reset(); // jumps to the settings
            amount = backwards ? 1.0 : 0.0;
        }
        wantReverse = backwards;
        snap = false;
    }
    void process (float* l, float* r, int n) override
    {
        if (! wantReverse && amount <= 0.0)
        {
            reverb.process (l, r, n);
            return;
        }
        if (wantReverse && amount >= 1.0)
        {
            reverse.process (l, r, n);
            return;
        }
        float otherL[64], otherR[64];
        for (int start = 0; start < n; start += 64)
        {
            const int count = std::min (64, n - start);
            std::copy (l + start, l + start + count, otherL);
            std::copy (r + start, r + start + count, otherR);
            reverb.process (l + start, r + start, count);
            reverse.process (otherL, otherR, count);
            for (int i = 0; i < count; ++i)
            {
                amount = wantReverse ? std::min (1.0, amount + step) : std::max (0.0, amount - step);
                l[start + i] += (float) (amount * (otherL[i] - l[start + i]));
                r[start + i] += (float) (amount * (otherR[i] - r[start + i]));
            }
        }
    }

private:
    rig::GuitarReverb reverb;
    ReverseVerbPedal reverse;
    double amount = 0.0, step = 0.001;
    bool wantReverse = false, snap = true;
};
} // namespace ofx::rigchain
