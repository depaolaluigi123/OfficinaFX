#include "ParallelHarmonicsPresets.h"

#include "ParallelHarmonicsIds.h"

namespace ofx::parallelharmonics
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Air And Sparkle", { { i::harmonicsMode, 0.f }, { i::edgeSend, 20.f }, { i::edgeReturn, -9.f }, { i::bodyReturn, -60.f }, { i::mix, 40.f } } },
        { "Tape Warmth", { { i::tapeSpeed, 2.f }, { i::tapeDepth, 40.f }, { i::bodySend, 18.f }, { i::bodyReturn, -9.f }, { i::edgeReturn, -18.f } } },
        { "Odd Body", { { i::harmonicsMode, 1.f }, { i::bodySend, 18.f }, { i::bodyReturn, -8.f }, { i::edgeReturn, -60.f }, { i::mix, 60.f } } },
        { "Even Glow", { { i::harmonicsMode, 0.f }, { i::edgeSend, 14.f }, { i::bodySend, 14.f }, { i::mix, 55.f } } },
        { "Full Spectrum", { { i::harmonicsMode, 3.f }, { i::edgeReturn, -14.f }, { i::bodyReturn, -14.f }, { i::mix, 50.f } } },
        { "Highs Only Bite", { { i::harmonicsMode, 1.f }, { i::edgeSend, 24.f }, { i::edgeReturn, -10.f }, { i::bodyReturn, -60.f } } },
        { "Gentle Master", { { i::tapeSpeed, 3.f }, { i::tapeDepth, 20.f }, { i::mix, 25.f }, { i::edgeReturn, -16.f }, { i::bodyReturn, -16.f } } },
    };
}
} // namespace ofx::parallelharmonics
