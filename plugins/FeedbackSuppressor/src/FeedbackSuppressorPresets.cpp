#include "FeedbackSuppressorPresets.h"

#include "FeedbackSuppressorIds.h"

namespace ofx::feedbacksuppressor
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Sound Check", { { i::mode, (float) kSetup }, { i::maxNotches, 16.0f }, { i::sensitivity, 70.0f },
                           { i::notchDepth, -24.0f } } },
        { "Live Speech", { { i::mode, (float) kLive }, { i::maxNotches, 8.0f }, { i::sensitivity, 45.0f },
                           { i::notchDepth, -15.0f }, { i::release, 4.0f } } },
        { "Live Band", { { i::mode, (float) kLive }, { i::maxNotches, 12.0f }, { i::sensitivity, 35.0f },
                         { i::notchDepth, -12.0f }, { i::notchWidth, 0.03f }, { i::release, 8.0f } } },
        { "Gentle Touch", { { i::sensitivity, 30.0f }, { i::notchDepth, -8.0f }, { i::notchWidth, 0.02f } } },
        { "Hard Cut", { { i::notchDepth, -36.0f }, { i::notchWidth, 0.08f }, { i::maxNotches, 20.0f } } },
        { "Narrow Surgical", { { i::notchWidth, 0.0125f }, { i::notchDepth, -30.0f }, { i::sensitivity, 60.0f } } },
        { "Quick Release", { { i::release, 1.0f }, { i::maxNotches, 6.0f } } },
    };
}
} // namespace ofx::feedbacksuppressor
