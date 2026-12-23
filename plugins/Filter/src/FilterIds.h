// Parameter ids of Officina Filter. Stable: never change them after a release.
#pragma once

namespace ofx::filter
{
namespace ids
{
    inline constexpr const char* type = "type";
    inline constexpr const char* slope = "slope";
    inline constexpr const char* cutoff = "cutoff";
    inline constexpr const char* resonance = "resonance";
    inline constexpr const char* drive = "drive";
    inline constexpr const char* crush = "crush";

    inline constexpr const char* lfoAmt = "lfoAmt";
    inline constexpr const char* seqAmt = "seqAmt";
    inline constexpr const char* envAmt = "envAmt";
    inline constexpr const char* lfoRes = "lfoRes";
    inline constexpr const char* seqRes = "seqRes";
    inline constexpr const char* envRes = "envRes";

    inline constexpr const char* lfoRate = "lfoRate";
    inline constexpr const char* lfoSync = "lfoSync";
    inline constexpr const char* lfoDiv = "lfoDiv";
    inline constexpr const char* lfoShape = "lfoShape";
    inline constexpr const char* stereoPhase = "stereoPhase";

    inline constexpr const char* seqSteps = "seqSteps";
    inline constexpr const char* seqRate = "seqRate";
    inline constexpr const char* seqSwing = "seqSwing";
    inline constexpr const char* seqSmooth = "seqSmooth";
    inline constexpr const char* step[16] = { "step1", "step2", "step3", "step4", "step5", "step6", "step7", "step8",
                                             "step9", "step10", "step11", "step12", "step13", "step14", "step15", "step16" };

    inline constexpr const char* envAttack = "envAttack";
    inline constexpr const char* envRelease = "envRelease";
    inline constexpr const char* envSens = "envSens";

    inline constexpr const char* delayOn = "delayOn";
    inline constexpr const char* delaySync = "delaySync";
    inline constexpr const char* delayTime = "delayTime";
    inline constexpr const char* delayDiv = "delayDiv";
    inline constexpr const char* delayFeedback = "delayFeedback";
    inline constexpr const char* delayMix = "delayMix";
    inline constexpr const char* route = "route";

    inline constexpr const char* mix = "mix";
    inline constexpr const char* outGain = "outGain";
    inline constexpr const char* hpfL = "hpfL";
    inline constexpr const char* hpfR = "hpfR";
    inline constexpr const char* lpfL = "lpfL";
    inline constexpr const char* lpfR = "lpfR";
    inline constexpr const char* link = "link";
} // namespace ids

enum FilterType { kLowPass = 0, kHighPass, kBandPass, kNotch, kPeak, kComb, kFormant };
enum Route { kFilterFirst = 0, kDelayFirst };
enum MeterSlot { kMeterOutL = 0, kMeterOutR };
} // namespace ofx::filter
