#include "SpectrumAnalyzerPresets.h"

#include "SpectrumAnalyzerIds.h"

namespace ofx::spectrumanalyzer
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Third Octave RTA", { { i::bands, (float) kBandsOct3 }, { i::detector, (float) kDetRms }, { i::response, (float) kRespMedium } } },
        { "Pink Noise Tuning", { { i::bands, (float) kBandsOct3 }, { i::weighting, (float) kWeightPink }, { i::response, (float) kRespSlow } } },
        { "Fine FFT", { { i::bands, (float) kBandsFft }, { i::resolution, 3.0f }, { i::response, (float) kRespSlow } } },
        { "Fast Peaks", { { i::detector, (float) kDetPeak }, { i::response, (float) kRespFast }, { i::resolution, 0.0f } } },
        { "Mid and Side", { { i::source, (float) kSrcSide }, { i::bands, (float) kBandsOct6 } } },
        { "Stereo Position", { { i::view, (float) kViewStereoField }, { i::bands, (float) kBandsOct3 } } },
        { "Level Meters", { { i::view, (float) kViewMeters } } },
    };
}
} // namespace ofx::spectrumanalyzer
