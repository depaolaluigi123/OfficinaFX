#include "InductorEQPresets.h"

#include "InductorEQIds.h"

namespace ofx::inductoreq
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Warm Tracking", { { i::model, (float) kThreeBand }, { i::hpf3, 1.0f }, { i::lf3Freq, 1.0f }, { i::lf3Gain, 3.0f }, { i::mf3Freq, 3.0f }, { i::mf3Gain, -2.0f }, { i::hf3Gain, 2.5f }, { i::preampDrive, 30.0f } } },
        { "Big Low End", { { i::model, (float) kThreeBand }, { i::lf3Freq, 0.0f }, { i::lf3Gain, 8.0f }, { i::mf3Freq, 1.0f }, { i::mf3Gain, -3.0f }, { i::hf3Gain, 1.5f }, { i::preampDrive, 55.0f } } },
        { "Surgical Cleanup", { { i::model, (float) kFourBand }, { i::hpf4, 2.0f }, { i::lmf4Freq, 2.0f }, { i::lmf4Gain, -4.0f }, { i::lmf4HiQ, 1.0f }, { i::hmf4Freq, 3.0f }, { i::hmf4Gain, 2.0f }, { i::lpf4, 4.0f } } },
        { "Master Glue", { { i::model, (float) kMastering }, { i::stereoMode, (float) kMidSide }, { i::mbFreq, 2.0f }, { i::mbGain, 1.5f }, { i::mbGainB, -1.0f }, { i::mtFreq, 3.0f }, { i::mtGain, 0.5f }, { i::mtGainB, 1.0f }, { i::mxFreq, 4.0f }, { i::mxGain, 2.0f }, { i::mxGainB, 2.5f } } },
        { "Open Top", { { i::model, (float) kMastering }, { i::mxFreq, 3.0f }, { i::mxGain, 3.5f }, { i::mxWidth, (float) kWide }, { i::mtFreq, 4.0f }, { i::mtGain, 1.0f }, { i::mtBell, 1.0f } } },
        { "Tube Lift And Dip", { { i::model, (float) kTubeShelf }, { i::tlFreq, 2.0f }, { i::tlBoost, 6.0f }, { i::tlCut, 3.0f }, { i::tmFreq, 4.0f }, { i::tmGain, -2.0f }, { i::thFreq, 3.0f }, { i::thGain, 4.0f }, { i::preampDrive, 40.0f } } },
        { "Tube Presence", { { i::model, (float) kTubeShelf }, { i::tmFreq, 5.0f }, { i::tmGain, 4.0f }, { i::thFreq, 4.0f }, { i::thGain, 3.0f }, { i::preampDrive, 25.0f } } },
    };
}
} // namespace ofx::inductoreq
