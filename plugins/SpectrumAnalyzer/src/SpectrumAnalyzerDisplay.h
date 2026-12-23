// Display helpers (GUI thread only): weighting curves, fractional-octave banding and stereo position per band.
#pragma once

#include "SpectrumAnalyzerIds.h"

#include <ofx/dsp/Spectrum.h>

#include <vector>

namespace ofx::spectrumanalyzer
{
/** Weighting in dB at `hz` (A and C as defined by the public IEC 61672 formulae; pink = +3 dB per octave around 1 kHz). */
double weightingDb (int weighting, double hz);

/** Converts per-bin levels (dB, numBins values from 0 Hz to Nyquist) into the displayed curve: weighting, then
    optional fractional-octave banding (power sum per band, shown as steps). `scratch` avoids per-frame allocation. */
void buildDisplay (const std::vector<float>& dbIn, double sampleRate, int bandMode, int weighting,
                   std::vector<float>& out, std::vector<double>& scratch);

struct BandPosition
{
    float hz = 0.0f;
    float position = 0.0f; ///< -1 = all energy left, 0 = centre, +1 = all right
    float levelDb = -200.0f;
};

/** Third-octave bands (25 Hz .. 20 kHz) from the left and right spectra of the analyser. */
void computePositions (const dsp::SpectrumAnalyser& left, const dsp::SpectrumAnalyser& right, std::vector<BandPosition>& out);
} // namespace ofx::spectrumanalyzer
