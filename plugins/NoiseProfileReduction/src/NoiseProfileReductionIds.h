// Parameter ids. Stable: never rename after a release.
#pragma once

#include "NoiseProfileReductionCurve.h"

#include <array>
#include <string>

namespace ofx::noiseprofilereduction
{
namespace ids
{
    inline constexpr const char* threshold = "threshold";
    inline constexpr const char* reduction = "reduction";
    inline constexpr const char* attack = "attack";
    inline constexpr const char* release = "release";
    inline constexpr const char* shelfFreq = "shelfFreq";
    inline constexpr const char* shelfGain = "shelfGain";
    inline constexpr const char* shelfWidth = "shelfWidth";
    inline constexpr const char* shapeMode = "shapeMode";
    inline constexpr const char* resolution = "resolution";
    inline constexpr const char* source = "source";
    inline constexpr const char* learn = "learn";
    inline constexpr const char* monitor = "monitor";

    /** Parameters of every curve point; the host id of point k (1..24) is "<name><k>", e.g. "curveFreq7". */
    enum CurveParam
    {
        cpOn = 0,
        cpType,
        cpFreq,
        cpGain,
        cpQ,
        cpSlope,
        kNumCurveParams
    };

    inline const char* curveParamName (int param)
    {
        static const char* const names[kNumCurveParams] = { "curveOn", "curveType", "curveFreq", "curveGain", "curveQ", "curveSlope" };
        return names[param];
    }

    /** Stable id of a curve parameter (point0 = 0..23). The pointer stays valid for the whole run. */
    inline const char* curve (int point0, int param)
    {
        static const auto table = [] {
            std::array<std::string, (size_t) kCurvePoints * kNumCurveParams> t;
            for (int b = 0; b < kCurvePoints; ++b)
                for (int p = 0; p < kNumCurveParams; ++p)
                    t[(size_t) (b * kNumCurveParams + p)] = std::string (curveParamName (p)) + std::to_string (b + 1);
            return t;
        }();
        return table[(size_t) (point0 * kNumCurveParams + param)].c_str();
    }
} // namespace ids

/** Choices of `shapeMode`: only append new ones. */
enum ShapeMode
{
    kShapeTreble = 0,
    kShapeCurve
};

/** Choices of `source`: two learned profiles, then the built-in ones. Only append new ones. */
enum Source
{
    kProfileA = 0,
    kProfileB,
    kWhite,
    kPink,
    kTapeHiss,
    kRecordSurface,
    kVentilation,
    kRumble,
    kFan,
    kNumSources
};
inline constexpr int kNumSlots = 2;

enum MeterSlot
{
    kMeterOutL = 0,
    kMeterOutR,
    kMeterRemoved ///< peak of the signal being removed
};
} // namespace ofx::noiseprofilereduction
