#include "PitchShifterPresets.h"

#include "PitchShifterIds.h"

namespace ofx::pitchshifter
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    using P = std::vector<std::pair<juce::String, float>>;
    auto voice = [] (int k, bool on, float pitch, float cents, float level, float pan, float delay, float formant = 0.0f)
    {
        return P { { i::voice (i::vOn, k), on ? 1.0f : 0.0f }, { i::voice (i::vPitch, k), pitch },
                   { i::voice (i::vCents, k), cents }, { i::voice (i::vLevel, k), level },
                   { i::voice (i::vPan, k), pan }, { i::voice (i::vDelay, k), delay },
                   { i::voice (i::vFormant, k), formant } };
    };
    auto join = [] (std::initializer_list<P> parts)
    {
        P out;
        for (auto& p : parts)
            out.insert (out.end(), p.begin(), p.end());
        return out;
    };
    const P harmony { { i::mode, (float) kHarmony }, { i::formant, 1.0f } };
    return {
        { "Default", {} },
        { "Octave Up", { { i::followScale, 0.0f }, { i::semitones, 12.0f }, { i::formant, 0.0f }, { i::mix, 100.0f } } },
        { "Octave Down", { { i::followScale, 0.0f }, { i::semitones, -12.0f }, { i::mix, 100.0f } } },
        { "Fifth Blend", { { i::followScale, 0.0f }, { i::semitones, 7.0f }, { i::mix, 45.0f }, { i::formant, 1.0f } } },
        { "Vocal Thirds", join ({ harmony, { { i::followScale, 0.0f } }, voice (1, true, 4, 0, -4, -55, 8), voice (2, true, 7, 0, -6, 55, 14),
                                  { { i::directLevel, 0.0f }, { i::directPan, 0.0f } } }) },
        { "Subtle Double", join ({ harmony, { { i::followScale, 0.0f } }, { { i::animation, 55.0f }, { i::directLevel, -2.0f } },
                                    voice (1, true, 0, 9, -5, -70, 18), voice (2, true, 0, -9, -5, 70, 27),
                                    voice (3, false, 0, 0, -6, 0, 0) }) },
        { "Octave Stack", join ({ harmony, { { i::followScale, 0.0f } }, voice (1, true, 12, 0, -6, -40, 0), voice (2, true, -12, 0, -4, 40, 0),
                                  voice (3, true, 24, 0, -12, 0, 0), voice (4, false, 12, 0, -6, 0, 0) }) },
        { "Wide Choir", join ({ harmony, { { i::followScale, 0.0f } }, { { i::animation, 70.0f }, { i::link, 1.0f }, { i::outGain, -3.0f } },
                                voice (1, true, 3, 0, -8, -90, 20), voice (2, true, 7, 0, -8, 90, 35),
                                voice (3, true, -5, 0, -8, -45, 50), voice (4, true, 12, 0, -8, 45, 65),
                                voice (5, true, -12, 0, -8, -20, 80), voice (6, true, 0, 14, -8, 20, 95) }) },
        { "Quick Detune", { { i::followScale, 0.0f }, { i::quality, (float) kLowLatency }, { i::semitones, 0.0f }, { i::cents, 14.0f }, { i::mix, 50.0f } } },
        { "Scale Harmony", join ({ harmony, { { i::followScale, 1.0f }, { i::directLevel, 0.0f } },
                                   voice (1, true, 4, 0, -5, -55, 0), voice (2, true, 7, 0, -7, 55, 0) }) },
    };
}
} // namespace ofx::pitchshifter
