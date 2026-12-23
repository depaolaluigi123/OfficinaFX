#include "VocoderPresets.h"

#include "VocoderIds.h"

namespace ofx::vocoder
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    using P = std::vector<std::pair<juce::String, float>>;
    auto notes = [] (std::initializer_list<int> list)
    {
        P p;
        int k = 1;
        for (int n : list)
            p.push_back ({ i::voicePitch (k++), (float) n });
        for (; k <= kFixedVoices; ++k)
            p.push_back ({ i::voicePitch (k), 0.0f });
        return p;
    };
    auto join = [] (std::initializer_list<P> parts)
    {
        P out;
        for (auto& p : parts)
            out.insert (out.end(), p.begin(), p.end());
        return out;
    };
    return {
        { "Default", {} },
        { "Robot Voice", join ({ notes ({ 45 }), { { i::synthWave, (float) kSquare }, { i::bands, 24.0f }, { i::smoothing, 3.0f },
                                                   { i::release, 60.0f }, { i::noiseMix, 5.0f } } }) },
        { "Choir Pad", join ({ notes ({ 48, 52, 55, 60 }), { { i::synthWave, (float) kDetunedSaw }, { i::detune, 22.0f },
                                                            { i::smoothing, 12.0f }, { i::release, 250.0f }, { i::spread, 80.0f },
                                                            { i::bands, 28.0f } } }) },
        { "Whisper", { { i::synthLevel, 0.0f }, { i::noiseMix, 100.0f }, { i::noiseFilter, 1500.0f }, { i::bands, 32.0f },
                       { i::smoothing, 4.0f }, { i::release, 80.0f } } },
        { "Bright Talk Box", join ({ notes ({ 52, 59 }), { { i::synthWave, (float) kPulse }, { i::pulseWidth, 18.0f },
                                                            { i::formantShift, 3.0f }, { i::modulatorMix, 15.0f },
                                                            { i::eqGain (5), 6.0f }, { i::eqFreq (5), 6000.0f } } }) },
        { "Deep Formant", join ({ notes ({ 36, 43 }), { { i::formantShift, -5.0f }, { i::bands, 16.0f }, { i::release, 140.0f } } }) },
        { "Wide Sweep", join ({ notes ({ 55, 62, 67 }), { { i::synthWave, (float) kDetunedSaw }, { i::spread, 100.0f },
                                                           { i::bands, 36.0f }, { i::sustain, 60.0f }, { i::release, 180.0f } } }) },
        { "Dry Blend", { { i::modulatorMix, 30.0f }, { i::vocoderMix, 90.0f }, { i::bands, 24.0f } } },
    };
}
} // namespace ofx::vocoder
