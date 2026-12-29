// OfficinaFX - guitar reverb: spring, room, plate and hall. GPLv3.
#pragma once

#include <juce_core/juce_core.h>

#include <memory>

namespace ofx::rig
{
/** Stereo, dry level always 1, wet added on top (about -3 dB at amount 10). Amount (or mix) 0 is bit-exact dry.
    prepare() allocates; every other method is real-time safe and belongs to the audio thread. */
class GuitarReverb
{
public:
    /** The first four are the types of typeNames(); the others are offered by pedals that list them. */
    enum class Type
    {
        Spring = 0, Room, Plate, Hall,
        Bloom, Vintage, PlateBright, PlateWarm, PlateDark, Chamber, Ambience, Church, Gated, NonLinear
    };

    /** "Spring", "Room", "Plate", "Hall": choice items in the order of Type. */
    static juce::StringArray typeNames();

    GuitarReverb();
    ~GuitarReverb();

    void prepare (double sampleRate, int maxBlockSize);
    /** Clears the tail and jumps to the current settings. */
    void reset() noexcept;

    void setType (Type type) noexcept;
    /** 0..10, 0 = exactly dry. */
    void setAmount (float knob) noexcept;
    /** Pedal form of setAmount(): 0..1 (0 = exactly dry, 1 = amount 10). */
    void setMix (float mix01) noexcept { setAmount (mix01 * 10.0f); }
    /** 0..1: half to twice the decay time of the type; 0.5 (default) = the type's own. */
    void setDecay (float decay01) noexcept;
    /** 0..1: dark to bright; 0.5 (default) = the type's own. */
    void setTone (float tone01) noexcept;

    /** R may be nullptr (mono). */
    void process (float* left, float* right, int numSamples) noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
} // namespace ofx::rig
