// Officina Parametric EQ - band filter design (analog prototypes -> digital biquad sections). GPLv3.
//
// Every band is described by an analog prototype in normalised frequency (s / w0). Two ways to
// discretise it:
//   Bilinear  prewarped bilinear transform at the band frequency (the cookbook biquads). Exact at
//             the centre frequency, cramped towards Nyquist ("Zero latency" mode).
//   Matched   poles from the matched-Z transform, numerator solved so that the digital magnitude
//             equals the analog magnitude at DC, at the band frequency and at Nyquist ("Natural"
//             mode and the linear-phase designs). Minimum phase, no cramping near Nyquist.
#pragma once

#include "ParametricEQIds.h"

#include <ofx/dsp/Biquad.h>

#include <atomic>

namespace ofx::parametriceq
{
enum class DesignMode
{
    Bilinear,
    Matched
};

/** One band as the filter designer understands it. `slope` is the index of the slope list
    (0 = 6 dB/oct ... 8 = 96 dB/oct); shelves use 6 dB/oct for index 0 and 12 dB/oct otherwise. */
struct BandSpec
{
    int type = kBell;
    double freq = 1000.0;
    double gainDb = 0.0;
    double q = 1.0;
    int slope = 1;
};

/** Cascade of up to kMaxSections biquads (first-order sections use b2 = a2 = 0). */
struct SectionSet
{
    int count = 0;
    dsp::BiquadCoeffs c[kMaxSections];
};

inline constexpr int kNumSlopes = 9;
/** Filter order of a cut for a slope index (1, 2, 3, 4, 5, 6, 8, 12, 16). */
int cutOrder (int slopeIndex) noexcept;
inline bool typeHasGain (int type) noexcept
{
    return type == kBell || type == kLowShelf || type == kHighShelf || type == kTiltShelf;
}
/** Bands whose gain can be driven by the dynamics section. */
inline bool typeSupportsDynamics (int type) noexcept
{
    return type == kBell || type == kLowShelf || type == kHighShelf;
}

void designBand (const BandSpec& spec, double sampleRate, DesignMode mode, SectionSet& out);

/** Pre-computed trigonometry of one frequency, shared by all sections when evaluating a curve. */
struct FreqPoint
{
    double c1, s1, c2, s2;
    static FreqPoint make (double hz, double sampleRate) noexcept;
};

/** Squared magnitude of one section / of a whole cascade. */
double sectionMagnitudeSquared (const dsp::BiquadCoeffs& c, const FreqPoint& p) noexcept;
double setMagnitudeSquared (const SectionSet& set, const FreqPoint& p) noexcept;
double setMagnitudeDb (const SectionSet& set, double sampleRate, double hz) noexcept;

// ---------------------------------------------------------------------------------------------
// Parameter snapshots (read from the host parameters, used by the audio engine, the linear-phase
// designer, the auto-gain and the display)

struct BandParams
{
    bool on = false;
    int type = kBell;
    float freq = 1000.0f, gain = 0.0f, q = 1.0f;
    int slope = 1, place = kStereo;
    bool dyn = false;
    float thr = -30.0f, range = -6.0f, attack = 10.0f, release = 100.0f;
};

struct GlobalParams
{
    int phaseMode = kZeroLatency, quality = 1;
    float inGain = 0.0f, outGain = 0.0f;
    bool autoGain = false;
    float gainScale = 100.0f;
    int analyzer = 3, analyzerSpeed = 1, analyzerRange = 1, ab = 0, character = kClean;
    float outPan = 0.0f;
    bool invL = false, invR = false, mono = false;
};

struct Snapshot
{
    GlobalParams g;
    BandParams b[kNumBands];
};

/** Gain of a band after the global "gain scale" (percent), limited to +-60 dB. */
double scaledGainDb (double gainDb, double scalePercent) noexcept;

/** Band spec of a snapshot band using its static gain. */
BandSpec makeSpec (const BandParams& bp, double scalePercent) noexcept;

/** Pink-weighted average gain of the whole curve (20 Hz - 20 kHz, equal weight per octave, power
    average, taking placement into account for uncorrelated stereo material); returns the
    compensation in dB (negative of the average), limited to +-24 dB. Uses the static band gains. */
double computeAutoGainDb (const Snapshot& s, double sampleRate, DesignMode mode);

/** Dynamic bands (static view): total response in dB of all active bands at `hz`. */
double totalResponseDb (const SectionSet* sets, int numSets, double sampleRate, double hz) noexcept;
} // namespace ofx::parametriceq
