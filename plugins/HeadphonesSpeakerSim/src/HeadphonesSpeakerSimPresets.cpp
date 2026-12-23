#include "HeadphonesSpeakerSimPresets.h"

#include "HeadphonesSpeakerSimIds.h"

namespace ofx::headphonesspeakersim
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Near Field", { { i::angle, 45.0f }, { i::distance, 0.8f }, { i::room, 8.0f } } },
        { "Wide Speakers", { { i::angle, 80.0f }, { i::distance, 2.0f }, { i::room, 15.0f }, { i::bassTone, 0.5f } } },
        { "Living Room", { { i::angle, 55.0f }, { i::distance, 2.8f }, { i::room, 65.0f }, { i::bassTone, 1.0f } } },
        { "Dry", { { i::room, 0.0f } } },
        { "Mono Check", { { i::check, (float) kCheckMono }, { i::room, 10.0f } } },
    };
}
} // namespace ofx::headphonesspeakersim
