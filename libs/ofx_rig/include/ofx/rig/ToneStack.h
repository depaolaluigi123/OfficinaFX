// OfficinaFX - three band tone control: low shelf 130 Hz, peak 650 Hz, high shelf 2.8 kHz. GPLv3.
#pragma once

#include <ofx/dsp/Biquad.h>

namespace ofx::rig
{
/** Stereo. Knobs 0..10 with the bipolarDb() law. Bit-exact bypass with all three at 5.
    No allocation; every method except prepare() may be called on the audio thread. */
class ToneStack
{
public:
    void prepare (double sampleRate) noexcept;
    /** Clears the filters and jumps to the last knob values given. */
    void reset() noexcept;
    void setKnobs (float bass, float mid, float treble) noexcept;
    /** R may be nullptr (mono). */
    void process (float* left, float* right, int numSamples) noexcept;

private:
    void updateCoefficients() noexcept;
    bool isFlat() const noexcept;

    double fs = 44100.0;
    double targetDb[3] = {}, currentDb[3] = {};
    double step = 0.0;
    int flushSamples = 0;
    bool active = false;
    dsp::Biquad filters[2][3];
};
} // namespace ofx::rig
