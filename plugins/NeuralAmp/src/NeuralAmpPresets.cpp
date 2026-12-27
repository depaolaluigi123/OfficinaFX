#include "NeuralAmpPresets.h"

#include "NeuralAmpIds.h"

namespace ofx::neuralAmp
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Clean Compressed",
          { { i::compOn, 1.0f }, { i::compThreshold, 4.0f }, { i::compLevel, 6.0f }, { i::gain, 4.0f }, { i::treble, 5.5f },
            { i::reverb, 2.0f }, { i::reverbType, 1.0f } } },
        { "Tight High Gain",
          { { i::gateOn, 1.0f }, { i::gateThreshold, 5.5f }, { i::gain, 6.5f }, { i::bass, 3.5f }, { i::mid, 5.5f },
            { i::treble, 5.5f } } },
        { "Spring Ambience", { { i::reverb, 5.5f }, { i::reverbType, 0.0f } } }
    };
}
} // namespace ofx::neuralAmp
