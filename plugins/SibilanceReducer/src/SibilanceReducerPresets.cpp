#include "SibilanceReducerPresets.h"

#include "SibilanceReducerIds.h"

namespace ofx::sibilancereducer
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Vocal Gentle", { { i::detLow, 5000.0f }, { i::detHigh, 9000.0f }, { i::threshold, -28.0f },
                            { i::ratio, 3.0f }, { i::range, -8.0f }, { i::attack, 1.5f }, { i::release, 100.0f } } },
        { "Vocal Strong", { { i::detLow, 4500.0f }, { i::detHigh, 10000.0f }, { i::threshold, -34.0f },
                            { i::ratio, 8.0f }, { i::range, -18.0f }, { i::attack, 0.6f }, { i::release, 60.0f },
                            { i::lookahead, 2.0f } } },
        { "Auto Speech", { { i::autoThreshold, 1.0f }, { i::threshold, -9.0f }, { i::ratio, 5.0f },
                           { i::range, -14.0f }, { i::detLow, 4000.0f }, { i::detHigh, 11000.0f } } },
        { "Broadcast Wide", { { i::mode, (float) kWide }, { i::detLow, 5500.0f }, { i::detHigh, 9500.0f },
                              { i::threshold, -26.0f }, { i::ratio, 4.0f }, { i::range, -6.0f },
                              { i::release, 120.0f } } },
        { "Bright Shelf", { { i::filterShape, (float) kHighShelf }, { i::linkBands, 0.0f }, { i::suppLow, 6000.0f },
                            { i::detLow, 5000.0f }, { i::detHigh, 12000.0f }, { i::threshold, -30.0f },
                            { i::ratio, 4.0f }, { i::range, -10.0f } } },
        { "Hi-Hat Taming", { { i::detLow, 7000.0f }, { i::detHigh, 14000.0f }, { i::threshold, -24.0f },
                             { i::ratio, 3.0f }, { i::range, -9.0f }, { i::attack, 0.3f }, { i::release, 40.0f } } },
        { "Male Voice Low Ess", { { i::detLow, 3000.0f }, { i::detHigh, 7500.0f }, { i::threshold, -30.0f },
                                  { i::ratio, 4.0f }, { i::range, -12.0f } } },
    };
}
} // namespace ofx::sibilancereducer
