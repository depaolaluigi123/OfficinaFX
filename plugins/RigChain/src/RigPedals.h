// OfficinaFX Rig Chain - the neural model pedal (also used as the amp) and the reverb pedal. GPLv3.
#pragma once

#include "Pedal.h"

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

class ReverbPedal : public Pedal
{
public:
    void prepare (double fs, int maxBlock) override { reverb.prepare (fs, maxBlock); }
    void reset() override
    {
        reverb.reset();
        snap = true;
    }
    void setKnobs (const float* k, const dsp::HostTempo&) override
    {
        reverb.setType ((rig::GuitarReverb::Type) stepIndex (pedalInfo (Reverb).knobs[0], k[0]));
        reverb.setDecay (k[1]);
        reverb.setTone (k[2]);
        reverb.setMix (k[3]);
        if (snap)
            reverb.reset(); // jumps to the settings
        snap = false;
    }
    void process (float* l, float* r, int n) override { reverb.process (l, r, n); }

private:
    rig::GuitarReverb reverb;
    bool snap = true;
};
} // namespace ofx::rigchain
