// Officina Impulse Response Loader - zero-latency non-uniform partitioned convolution engine (2 inputs, 2 outputs).
#pragma once

#include <ofx/dsp/Fft.h>

#include <array>
#include <memory>
#include <vector>

namespace ofx::impulseresponseloader
{
/** Kernel matrix: index out * 2 + in (0 = L, 1 = R). Empty vectors mean "no path". */
using Kernels = std::array<std::vector<double>, 4>;

/** One uniform-partition tier. Its output is delayed by 2 * P samples (the work is spread over a whole block,
    so the CPU load is smooth); it therefore convolves the part of the kernel that starts at tap 2 * P. */
class ConvTier
{
public:
    /** Allocates and transforms the kernel taps [2P, end). Not for the audio thread. */
    void build (int partitionSize, const Kernels& kernels, int tapEnd);
    int numParts() const noexcept { return parts; }
    void reset() noexcept;
    /** Adds the tier's output to out0 / out1. */
    void process (const float* in0, const float* in1, float* out0, float* out1, int n) noexcept;

private:
    void accumulate (int upTo) noexcept;
    void boundary() noexcept;

    int P = 64, parts = 0;
    ofx::dsp::Fft fft;
    bool has[2][2] = {};
    std::vector<ofx::dsp::Cpx> kern[2][2], fdl[2], acc[2], work;
    std::vector<double> frame[2];
    std::vector<float> outBlock[2];
    int pos = 0, fdlPos = 0, accPart = 0;
};

/** Direct-form head of the kernels (taps [0, H)). */
class DirectHead
{
public:
    void build (const Kernels& kernels, int numTaps);
    void reset() noexcept;
    void process (const float* in0, const float* in1, float* out0, float* out1, int n) noexcept;

private:
    int H = 0, w = 0;
    std::vector<double> h[2][2];
    bool has[2][2] = {};
    std::vector<double> hist[2];
};

class ConvEngine
{
public:
    static constexpr int kHead = 128;

    /** Builds everything for the kernels (builder thread). */
    void build (const Kernels& kernels);
    void reset() noexcept;
    /** Outputs are overwritten. No latency. */
    void process (const float* inL, const float* inR, float* outL, float* outR, int n) noexcept;
    int length() const noexcept { return totalLength; }

private:
    DirectHead head;
    std::vector<std::unique_ptr<ConvTier>> tiers;
    int totalLength = 0;
};
} // namespace ofx::impulseresponseloader
