// Officina Parametric EQ - linear-phase engine: four partitioned FIR convolvers (L, R, Mid, Side) whose
// kernels are designed on a background thread and handed to the audio thread without locks. GPLv3.
#pragma once

#include "ParametricEQAccess.h"

#include <ofx/dsp/PartitionedConvolver.h>

#include <atomic>
#include <memory>
#include <vector>

namespace ofx::parametriceq
{
/** The Left / Right responses (bands placed Stereo, Left, Right) and the Mid / Side responses
    (bands placed Mid, Side) are folded into one 2x2 matrix of symmetric FIR kernels, so the whole
    chain is linear phase with the latency of a single convolution.

    Threads:
      worker   designs kernels from the host parameters whenever they changed (generation counter),
               builds / frees the convolver sets (allocation) and hands them over;
      audio    adopt() / release() / process() only touch atomics and pre-built memory.

    A "set" is used by the audio thread only between adopt() and release(). While it is in use the
    worker only updates it through PartitionedConvolver::submitKernel() (cross-faded swap); sets
    are freed by the worker a few blocks after the audio thread released them. */
class LinearEngine : private juce::Thread
{
public:
    explicit LinearEngine (const ParamAccess& access);
    ~LinearEngine() override;

    /** Quality index 0..3 (Low, Medium, High, Max). Latency in samples for a sample rate. */
    static int latencyFor (int quality, double sampleRate) noexcept;
    static int tapsFor (int quality, double sampleRate) noexcept;

    /** Message / prepare thread. Stops the worker, drops everything, restarts it. If `wanted`, the
        set for `quality` is built synchronously so the audio thread can adopt it immediately. */
    void prepare (double sampleRate, bool wanted, int quality);
    void stop();

    // any thread
    void setWanted (bool wanted, int quality) noexcept
    {
        quality_.store (quality);
        wanted_.store (wanted);
    }
    void parametersChanged() noexcept { generation.fetch_add (1); }

    // audio thread -------------------------------------------------------------------------------
    void tick() noexcept { blockCounter.fetch_add (1, std::memory_order_relaxed); }
    bool hasReady (int quality) const noexcept;
    /** Takes the prepared set of that quality (if any) and starts using it. */
    bool adopt (int quality) noexcept;
    void release() noexcept;
    int activeQuality() const noexcept;
    void reset() noexcept;
    /** In place; n <= 64; the engine must be active. */
    void process (float* l, float* r, int n) noexcept;

    // tests --------------------------------------------------------------------------------------
    /** Waits until a set of the wanted quality exists (ready or active) and is up to date. */
    bool waitUntilSettled (int timeoutMs);

private:
    struct Set;

    void run() override;
    void service();
    void sweep();
    std::unique_ptr<Set> buildSet (int quality, uint32_t gen);
    bool designInto (Set& set, uint32_t gen, bool immediate);
    bool allIdle (const Set& set) const noexcept;

    const ParamAccess& access;
    double fs = 44100.0;

    std::atomic<bool> wanted_ { false };
    std::atomic<int> quality_ { 1 };
    std::atomic<uint32_t> generation { 1 };
    std::atomic<uint64_t> blockCounter { 0 };

    mutable std::atomic<int> readers { 0 };  ///< threads currently dereferencing ready / published
    std::atomic<Set*> ready { nullptr };     ///< built, not yet adopted
    std::atomic<Set*> published { nullptr }; ///< in use by the audio thread
    Set* current = nullptr;                  ///< audio thread's own copy
    std::vector<std::unique_ptr<Set>> owned; ///< worker thread only (or while it is stopped)
};
} // namespace ofx::parametriceq
