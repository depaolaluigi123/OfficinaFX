#include "OptoCompressorPresets.h"

#include "OptoCompressorIds.h"

namespace ofx::optocompressor
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Vocal Leveling", { { i::peakReduction, 45.0f }, { i::gain, 8.0f }, { i::mode, (float) kCompress },
                             { i::cell, (float) kCellA }, { i::hfEmphasis, 20.0f } } },
        { "Bass Smooth", { { i::peakReduction, 38.0f }, { i::gain, 7.0f }, { i::cell, (float) kCellA },
                           { i::analog, 25.0f } } },
        { "Bright Guitar", { { i::peakReduction, 50.0f }, { i::gain, 9.0f }, { i::cell, (float) kCellB },
                             { i::hfEmphasis, 40.0f } } },
        { "Hard Limit", { { i::peakReduction, 60.0f }, { i::gain, 6.0f }, { i::mode, (float) kLimit },
                          { i::cell, (float) kCellB } } },
        { "Warm Bus", { { i::peakReduction, 25.0f }, { i::gain, 4.0f }, { i::analog, 45.0f }, { i::mix, 85.0f } } },
        { "Parallel Squash", { { i::peakReduction, 80.0f }, { i::gain, 14.0f }, { i::mode, (float) kLimit },
                               { i::mix, 35.0f } } },
        { "Gentle Touch", { { i::peakReduction, 18.0f }, { i::gain, 2.0f }, { i::cell, (float) kCellB } } },
    };
}
} // namespace ofx::optocompressor
