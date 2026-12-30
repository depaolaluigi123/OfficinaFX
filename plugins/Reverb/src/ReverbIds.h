// Officina Reverb - parameter ids. They are stored in sessions: never rename them after a release.
#pragma once

namespace ofx::reverb
{
namespace ids
{
    inline constexpr const char* algorithm = "algorithm";
    inline constexpr const char* plateType = "plateType";
    inline constexpr const char* damper = "damper";
    inline constexpr const char* preDelay = "preDelay";
    inline constexpr const char* preDelaySync = "preDelaySync";
    inline constexpr const char* size = "size";
    inline constexpr const char* decay = "decay";
    inline constexpr const char* buildup = "buildup";
    inline constexpr const char* diffusion = "diffusion";
    inline constexpr const char* density = "density";
    inline constexpr const char* earlyLevel = "earlyLevel";
    inline constexpr const char* tailLevel = "tailLevel";
    inline constexpr const char* erModel = "erModel";
    inline constexpr const char* distance = "distance";
    inline constexpr const char* roomSize = "roomSize";
    inline constexpr const char* roomVariation = "roomVariation";
    inline constexpr const char* erAbsorb = "erAbsorb";
    inline constexpr const char* erLowCut = "erLowCut";
    inline constexpr const char* lowRatio = "lowRatio";
    inline constexpr const char* lowFreq = "lowFreq";
    inline constexpr const char* highRatio = "highRatio";
    inline constexpr const char* highFreq = "highFreq";
    inline constexpr const char* modRate = "modRate";
    inline constexpr const char* modDepth = "modDepth";
    inline constexpr const char* width = "width";
    inline constexpr const char* decorrelation = "decorrelation";
    inline constexpr const char* inLowCut = "inLowCut";
    inline constexpr const char* inHighCut = "inHighCut";
    inline constexpr const char* eqLsFreq = "eqLsFreq";
    inline constexpr const char* eqLsGain = "eqLsGain";
    inline constexpr const char* eqLbFreq = "eqLbFreq";
    inline constexpr const char* eqLbGain = "eqLbGain";
    inline constexpr const char* eqLbQ = "eqLbQ";
    inline constexpr const char* eqHbFreq = "eqHbFreq";
    inline constexpr const char* eqHbGain = "eqHbGain";
    inline constexpr const char* eqHbQ = "eqHbQ";
    inline constexpr const char* eqHsFreq = "eqHsFreq";
    inline constexpr const char* eqHsGain = "eqHsGain";
    inline constexpr const char* dynMode = "dynMode";
    inline constexpr const char* dynThr = "dynThr";
    inline constexpr const char* dynRange = "dynRange";
    inline constexpr const char* dynRecovery = "dynRecovery";
    inline constexpr const char* freeze = "freeze";
    inline constexpr const char* drive = "drive";
    inline constexpr const char* analog = "analog";
    inline constexpr const char* wetDry = "wetDry";
    inline constexpr const char* dry = "dry";
    inline constexpr const char* wet = "wet";
    inline constexpr const char* wetOnly = "wetOnly";
} // namespace ids

enum Algorithm
{
    kRoom = 0,
    kHall,
    kChamber,
    kPlate,
    kAmbience,
    kChurch,
    kSpring,
    kReverse,
    kGated,
    kNonLinear,
    kBloom,
    kVintageDigital,
    kNumAlgorithms
};

enum ErModel
{
    kErOff = 0,
    kErSmallRoom,
    kErLargeRoom,
    kErHall,
    kErStudio,
    kErStage,
    kNumErModels
};

enum DynMode
{
    kDynOff = 0,
    kDynDuck,
    kDynExpand
};

/** Meter slots (dB). */
enum MeterSlot
{
    kMeterInL = 0,
    kMeterInR,
    kMeterOutL,
    kMeterOutR,
    kMeterDyn,    ///< dynamics gain reduction, positive dB
    kMeterTail,   ///< level of the reverb tail (wet)
    kMeterActive  ///< > 0 while the shaped envelope (reverse/gated/non-linear) is open
};
} // namespace ofx::reverb
