// Pure DSP helpers of Officina Graphic EQ: band design and analytic response. GPLv3.
#pragma once

#include "GraphicEQIds.h"

namespace ofx::graphiceq
{
/** Host parameters, read once per block. Gains are in dB, as set by the user (before scale / range). */
struct Settings
{
    float gain[kNumSets][kMaxBands] = {};
    float freq[kMaxBands] = {}; ///< Hz in force (defaults already resolved)
    int bands = 30;             ///< bands in use: 4 ... 31
    int link = kLinked;
    int rangeDb = 12;
    int qMode = kProportionalQ;
    float q = kQDefault;
    float scalePercent = 100.0f;
    float outGainDb = 0.0f;
    float hpf = 0.0f; ///< Hz, 0 = off
    float lpf = 0.0f; ///< Hz, 0 = off
};

struct Coeffs
{
    double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
};

/** Gain actually applied: user gain * scale, limited to the selected range. */
double effectiveGainDb (double userGainDb, double scalePercent, int rangeDb) noexcept;

/** Default frequency (Hz) of band `band0` when `count` bands are in use. */
double defaultFrequency (int count, int band0) noexcept;

/** Frequency in force for a stored `freq<k>` value: the default one when it is Auto. */
double resolveFrequency (float stored, int count, int band0) noexcept;

/** Multiplier of Q for `count` bands: 1 with 30 (third-octave) bands, lower when the bands are further
    apart, so that neighbouring bands always join without holes. */
double qScale (int count) noexcept;

/** Q of a band: constant, or narrowing as the gain rises (proportional). */
double bandQ (int qMode, double q, double effectiveDb) noexcept;

Coeffs peakingCoeffs (double fs, double f0, double q, double gainDb) noexcept;
Coeffs butterworth2 (double fs, double f0, bool highPass) noexcept;

double magnitudeDb (const Coeffs& c, double fs, double f) noexcept;

/** Response (dB) of the bands of one set (plus the filters if `withFilters`), at frequency f. */
double responseDb (const Settings& s, int set, double fs, double f, bool withFilters = false) noexcept;

/** Real-valued parameter limits shared by the processor and the GUI. */
inline constexpr float kBandLimit = 48.0f;
} // namespace ofx::graphiceq
