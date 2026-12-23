// Parameter ids. Stable: never rename after a release.
#pragma once

namespace ofx::phasealign::ids
{
inline constexpr const char* mode = "mode";
inline constexpr const char* monitor = "monitor";
inline constexpr const char* capture = "capture";

inline constexpr const char* aPhaseFlip = "aPhaseFlip";
inline constexpr const char* aGain = "aGain";
inline constexpr const char* aDelay = "aDelay";
inline constexpr const char* aApType1 = "aApType1";
inline constexpr const char* aApFreq1 = "aApFreq1";
inline constexpr const char* aApQ1 = "aApQ1";
inline constexpr const char* aApType2 = "aApType2";
inline constexpr const char* aApFreq2 = "aApFreq2";
inline constexpr const char* aApQ2 = "aApQ2";

inline constexpr const char* bPhaseFlip = "bPhaseFlip";
inline constexpr const char* bGain = "bGain";
inline constexpr const char* bDelay = "bDelay";
inline constexpr const char* bApType1 = "bApType1";
inline constexpr const char* bApFreq1 = "bApFreq1";
inline constexpr const char* bApQ1 = "bApQ1";
inline constexpr const char* bApType2 = "bApType2";
inline constexpr const char* bApFreq2 = "bApFreq2";
inline constexpr const char* bApQ2 = "bApQ2";

inline constexpr const char* xover = "xover";
inline constexpr const char* subLink = "subLink";
inline constexpr const char* subPhaseL = "subPhaseL";
inline constexpr const char* subDelayL = "subDelayL";
inline constexpr const char* subGainL = "subGainL";
inline constexpr const char* subPhaseR = "subPhaseR";
inline constexpr const char* subDelayR = "subDelayR";
inline constexpr const char* subGainR = "subGainR";
inline constexpr const char* soloTops = "soloTops";
inline constexpr const char* soloSubs = "soloSubs";
} // namespace ofx::phasealign::ids

namespace ofx::phasealign
{
enum Mode { kAlign = 0, kSubTop };
enum Monitor { kMonA = 0, kMonB, kMonSum, kMonDiff };
enum ApType { kApOff = 0, kAp1st, kAp2nd, kApShelf };
} // namespace ofx::phasealign
