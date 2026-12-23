// Officina Impulse Response Loader - impulse response tools: synthetic IR generators and the editing pipeline.
#pragma once

#include "ImpulseResponseLoaderEngine.h"
#include "ImpulseResponseLoaderIds.h"

#include <vector>

namespace ofx::impulseresponseloader
{
/** A decoded or generated impulse response: one or more channels of audio at its own sample rate. */
struct SourceIr
{
    std::vector<std::vector<float>> channels;
    double sampleRate = 44100.0;
    bool empty() const noexcept { return channels.empty() || channels[0].empty(); }
};

/** Editing parameters shared by both slots. */
struct IrEdit
{
    int format = kFormatAuto;
    double startMs = 0.0;
    double lengthPercent = 100.0;
    double stretchPercent = 100.0;
    bool reverse = false;
    bool normalize = true;
};

/** Our own synthetic impulse responses (filtered noise, reflection patterns, resonance models), generated
    deterministically at the requested sample rate. `source` is one of the generated Source values. */
SourceIr generateIr (int source, double sampleRate);

/** Runs the whole pipeline: channel mapping, resampling + stretch, start trim, length / fade, reverse,
    normalisation. Result is at hostRate; at most kMaxIrSamples long. */
Kernels buildKernels (const SourceIr& src, const IrEdit& edit, double hostRate);

/** Windowed-sinc resampling of one channel by `ratio` (output length = input length * ratio). */
std::vector<double> resample (const std::vector<double>& in, double ratio);

/** Coarse peak envelope (0..1 linear, `points` values) of the longest path, for the display. */
std::vector<float> peakEnvelope (const Kernels& k, int points);
} // namespace ofx::impulseresponseloader
