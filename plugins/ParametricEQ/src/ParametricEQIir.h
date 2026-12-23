// Officina Parametric EQ - real-time IIR band engine (Zero latency and Natural phase modes). GPLv3.
#pragma once

#include "ParametricEQBands.h"

#include <ofx/dsp/EnvelopeFollower.h>

namespace ofx::parametriceq
{
/** Runs the 24 bands over short chunks (at most kChunk samples), in place, in double precision.
    Inactive bands cost nothing; bands that are switched on/off, or whose parameters move, are
    cross-faded / smoothed so there are no clicks. Dynamic bands follow the level of the signal
    entering the band (band-passed around the band frequency) and move their gain between the
    static gain and the "range" gain. Nothing here allocates. */
class IirEngine
{
public:
    static constexpr int kChunk = 32;

    void prepare (double sampleRate);
    void reset() noexcept;

    /** x0 / x1: n <= kChunk samples (left / right), processed in place. With `mono` only x0 is
        processed (bands placed Left, Right or Side are skipped, Mid acts like Stereo). */
    void process (double* x0, double* x1, int n, const Snapshot& snapshot, bool mono, DesignMode mode) noexcept;

private:
    struct Tdf
    {
        double z1 = 0.0, z2 = 0.0;
    };

    struct Band
    {
        bool init = false;
        double mix = 0.0;
        double logF = 0.0, gain = 0.0, logQ = 0.0;
        int type = -1, slope = -1, place = -1;
        DesignMode mode = DesignMode::Bilinear;
        SectionSet set;
        Tdf st[2][kMaxSections];

        // dynamics
        dsp::BiquadCoeffs det;
        double detZ[2][2] = {};
        dsp::EnvelopeFollower env[2];
        float envAttack = -1.0f, envRelease = -1.0f;
        double detFreq = -1.0, detQ = -1.0;
        int detType = -1;
    };

    void resetBand (Band& b) const noexcept;

    double fs = 44100.0;
    Band bands[kNumBands];
};
} // namespace ofx::parametriceq
