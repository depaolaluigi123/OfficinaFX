#include "PassiveEQPresets.h"

#include "PassiveEQIds.h"

namespace ofx::passiveeq
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Low Lift And Dip", { { i::section, (float) kProgram }, { i::lowFreq, 2.0f }, { i::lowBoost, 5.0f }, { i::lowAtten, 5.0f } } },
        { "Silky Top", { { i::section, (float) kProgram }, { i::highFreq, 4.0f }, { i::highBoost, 4.0f }, { i::bandwidth, 7.0f }, { i::highAttenFreq, 2.0f }, { i::highAtten, 2.0f } } },
        { "Vocal Air", { { i::section, (float) kBoth }, { i::highFreq, 5.0f }, { i::highBoost, 3.5f }, { i::bandwidth, 6.0f }, { i::midFreq, 2.0f }, { i::midDip, 2.0f }, { i::tubeDrive, 20.0f } } },
        { "Kick Thump", { { i::section, (float) kProgram }, { i::lowFreq, 3.0f }, { i::lowBoost, 6.0f }, { i::lowAtten, 3.0f }, { i::highFreq, 0.0f }, { i::highBoost, 1.5f }, { i::tubeDrive, 30.0f } } },
        { "Mid Scoop", { { i::section, (float) kMid }, { i::midFreq, 6.0f }, { i::midDip, 5.0f }, { i::lmFreq, 3.0f }, { i::lmPeak, 2.0f }, { i::hmFreq, 3.0f }, { i::hmPeak, 3.0f } } },
        { "Mix Bus Warmth", { { i::section, (float) kBoth }, { i::lowFreq, 1.0f }, { i::lowBoost, 3.0f }, { i::highFreq, 6.0f }, { i::highBoost, 2.0f }, { i::bandwidth, 8.0f }, { i::tubeDrive, 40.0f }, { i::gain, -1.0f } } },
    };
}
} // namespace ofx::passiveeq
