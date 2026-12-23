#include "LoudnessMeterPresets.h"

#include "LoudnessMeterIds.h"

namespace ofx::loudnessmeter
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Broadcast ATSC", { { i::preset, (float) kAtsc }, { i::target, -24.0f }, { i::truePeakMax, -2.0f }, { i::shortMax, -21.0f }, { i::shortMin, -27.0f } } },
        { "Streaming", { { i::preset, (float) kStreaming }, { i::target, -14.0f }, { i::truePeakMax, -1.0f }, { i::shortMax, -11.0f }, { i::shortMin, -17.0f } } },
        { "Podcast", { { i::preset, (float) kPodcast }, { i::target, -16.0f }, { i::truePeakMax, -1.0f }, { i::shortMax, -13.0f }, { i::shortMin, -19.0f } } },
        { "Dialogue Check", { { i::hpOn, 1.0f }, { i::hpFreq, 80.0f }, { i::lpOn, 1.0f }, { i::lpFreq, 8000.0f } } },
        { "Safe Ceiling", { { i::preset, (float) kStreaming }, { i::target, -14.0f }, { i::truePeakMax, -1.0f }, { i::truePeakLimiter, 1.0f }, { i::shortMax, -11.0f }, { i::shortMin, -17.0f } } },
        { "Mono Check", { { i::channels, 1.0f }, { i::meterMode, (float) kMeterSumDiff } } },
        { "Wide Scale", { { i::momentaryScale, 1.0f } } },
    };
}
} // namespace ofx::loudnessmeter
