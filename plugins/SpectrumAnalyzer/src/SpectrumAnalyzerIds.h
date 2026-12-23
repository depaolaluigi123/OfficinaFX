// Parameter ids. Stable: never rename after a release.
#pragma once

namespace ofx::spectrumanalyzer::ids
{
inline constexpr const char* view = "view";
inline constexpr const char* bands = "bands";
inline constexpr const char* detector = "detector";
inline constexpr const char* weighting = "weighting";
inline constexpr const char* source = "source";
inline constexpr const char* response = "response";
inline constexpr const char* resolution = "resolution";
inline constexpr const char* hold = "hold";
inline constexpr const char* freeze = "freeze";
} // namespace ofx::spectrumanalyzer::ids

namespace ofx::spectrumanalyzer
{
enum View { kViewSpectrum = 0, kViewStereoField, kViewMeters };
enum Bands { kBandsFft = 0, kBandsOct1, kBandsOct3, kBandsOct6 };
enum Detector { kDetPeak = 0, kDetRms };
enum Weighting { kWeightFlat = 0, kWeightA, kWeightC, kWeightPink };
enum Source { kSrcStereo = 0, kSrcLeft, kSrcRight, kSrcMid, kSrcSide };
enum Response { kRespSlow = 0, kRespMedium, kRespFast };
} // namespace ofx::spectrumanalyzer
