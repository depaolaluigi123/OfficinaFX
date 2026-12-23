#include "LoFiPresets.h"

#include "LoFiIds.h"

namespace ofx::lofi
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Narrow Phone", { { i::bitDepth, 10.0f }, { i::sampleRate, 8000.0f }, { i::aliasing, 1.0f }, { i::lpPre, 3400.0f }, { i::saturation, 15.0f } } },
        { "Eight Bit Console", { { i::bitDepth, 8.0f }, { i::sampleRate, 11025.0f }, { i::aliasing, 0.0f }, { i::lpPost, 8000.0f } } },
        { "Crunchy Radio", { { i::bitDepth, 12.0f }, { i::sampleRate, 16000.0f }, { i::aliasing, 1.0f }, { i::saturation, 35.0f }, { i::jitter, 10.0f } } },
        { "Broken Sampler", { { i::bitDepth, 5.0f }, { i::sampleRate, 4000.0f }, { i::jitter, 35.0f }, { i::mix, 80.0f } } },
        { "Soft Dust", { { i::bitDepth, 14.0f }, { i::sampleRate, 22050.0f }, { i::aliasing, 1.0f }, { i::power, 60.0f } } },
        { "Tin Can", { { i::bitDepth, 6.0f }, { i::sampleRate, 6000.0f }, { i::linkResampler, 1.0f }, { i::saturation, 40.0f }, { i::outGain, -3.0f } } },
        { "Subtle Grit", { { i::bitDepth, 15.0f }, { i::saturation, 12.0f }, { i::jitter, 5.0f }, { i::sampleRate, 32000.0f }, { i::aliasing, 1.0f } } },
    };
}
} // namespace ofx::lofi
