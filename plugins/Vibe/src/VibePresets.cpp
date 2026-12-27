#include "VibePresets.h"

#include "VibeIds.h"

namespace ofx::vibe
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Slow Throb", { { i::speed, 1.1f }, { i::intensity, 85.0f }, { i::asymmetry, 70.0f }, { i::inertia, 140.0f } } },
        { "Deep Vibrato", { { i::mode, (float) kVibrato }, { i::speed, 4.5f }, { i::intensity, 80.0f }, { i::drive, 20.0f } } },
        { "Wide Swirl", { { i::speed, 1.8f }, { i::intensity, 75.0f }, { i::phase, 120.0f }, { i::feedback, 35.0f }, { i::volume, -1.0f } } },
    };
}
} // namespace ofx::vibe
