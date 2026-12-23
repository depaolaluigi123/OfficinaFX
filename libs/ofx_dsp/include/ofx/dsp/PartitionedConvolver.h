// OfficinaFX - uniformly partitioned FFT convolution (overlap-save) with a lock-free kernel swap. GPLv3.
#pragma once

#include <ofx/dsp/Fft.h>

#include <atomic>
#include <cstddef>
#include <vector>

namespace ofx::dsp
{
/** Single-channel FIR convolver for long kernels.
    - Latency: exactly partitionSize() samples (input is buffered in blocks).
    - prepare() allocates everything; process() never allocates or locks.
    - submitKernel() may be called from ANY non-audio thread while process() runs: the new kernel is
      transformed into the spare slot, then picked up by the audio thread at its next block boundary
      and cross-faded in over one partition (no clicks). It returns false while the previous kernel
      is still waiting to be picked up (just call it again later). Only one thread may submit. */
class PartitionedConvolver
{
public:
    void prepare (int partitionSize, int maxKernelLength)
    {
        P = partitionSize;
        fft.setOrder (log2i (2 * P));
        maxParts = std::max (1, (maxKernelLength + P - 1) / P);
        for (auto& s : kernels)
            s.assign ((size_t) maxParts * (size_t) (P + 1), Cpx {});
        fdl.assign ((size_t) maxParts * (size_t) (P + 1), Cpx {});
        work.assign ((size_t) (2 * P), Cpx {});
        designWork.assign ((size_t) (2 * P), Cpx {});
        acc.assign ((size_t) (P + 1), Cpx {});
        accOld.assign ((size_t) (P + 1), Cpx {});
        inFrame.assign ((size_t) (2 * P), 0.0);
        outBlock.assign ((size_t) P, 0.0f);
        reset();
        const double delta = 1.0;
        setKernelDirect (0, &delta, 1);
        activeSet.store (0);
        handoff.store (0);
    }

    int partitionSize() const noexcept { return P; }
    int getLatencySamples() const noexcept { return P; }
    int maxKernelLength() const noexcept { return maxParts * P; }

    void reset() noexcept
    {
        std::fill (fdl.begin(), fdl.end(), Cpx {});
        std::fill (inFrame.begin(), inFrame.end(), 0.0);
        std::fill (outBlock.begin(), outBlock.end(), 0.0f);
        pos = 0;
        fdlPos = 0;
    }

    /** True if submitKernel() would currently be accepted. */
    bool isIdle() const noexcept { return handoff.load (std::memory_order_acquire) == 0; }

    /** Non-audio thread. Kernel longer than maxKernelLength() is truncated. */
    bool submitKernel (const double* taps, int numTaps)
    {
        if (handoff.load (std::memory_order_acquire) != 0)
            return false;
        setKernelDirect (1 - activeSet.load (std::memory_order_relaxed), taps, numTaps);
        handoff.store (1, std::memory_order_release);
        return true;
    }

    /** For use while the audio thread is NOT running (e.g. right after prepare()): installs the kernel at once. */
    void setKernelImmediate (const double* taps, int numTaps)
    {
        setKernelDirect (activeSet.load (std::memory_order_relaxed), taps, numTaps);
    }

    /** Streams n samples (in may be the same buffer as out). */
    void process (const float* in, float* out, int n) noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            inFrame[(size_t) (P + pos)] = (double) in[i];
            out[i] = outBlock[(size_t) pos];
            if (++pos == P)
            {
                runBlock();
                pos = 0;
            }
        }
    }

private:
    static int log2i (int v) noexcept
    {
        int o = 0;
        while ((1 << o) < v)
            ++o;
        return o;
    }

    void setKernelDirect (int set, const double* taps, int numTaps)
    {
        const int len = std::min (numTaps, maxParts * P);
        const int parts = std::max (1, (len + P - 1) / P);
        for (int p = 0; p < parts; ++p)
        {
            for (int i = 0; i < 2 * P; ++i)
            {
                const int idx = p * P + i;
                designWork[(size_t) i] = { (i < P && idx < len) ? taps[idx] : 0.0, 0.0 };
            }
            fft.forward (designWork.data());
            std::copy (designWork.begin(), designWork.begin() + (P + 1), kernels[set].begin() + (std::ptrdiff_t) p * (P + 1));
        }
        numParts[set] = parts;
    }

    void accumulate (int set, std::vector<Cpx>& dest) const noexcept
    {
        std::fill (dest.begin(), dest.end(), Cpx {});
        const int parts = numParts[set];
        for (int j = 0; j < parts; ++j)
        {
            const Cpx* x = &fdl[(size_t) ((fdlPos + j) % maxParts) * (size_t) (P + 1)];
            const Cpx* h = &kernels[set][(size_t) j * (size_t) (P + 1)];
            for (int k = 0; k <= P; ++k)
            {
                dest[(size_t) k].re += x[k].re * h[k].re - x[k].im * h[k].im;
                dest[(size_t) k].im += x[k].re * h[k].im + x[k].im * h[k].re;
            }
        }
    }

    void toTime (const std::vector<Cpx>& spectrum) noexcept
    {
        for (int k = 0; k <= P; ++k)
            work[(size_t) k] = spectrum[(size_t) k];
        for (int k = 1; k < P; ++k)
            work[(size_t) (2 * P - k)] = conj (spectrum[(size_t) k]);
        work[(size_t) P].im = 0.0;
        work[0].im = 0.0;
        fft.inverse (work.data());
    }

    void runBlock() noexcept
    {
        int fadeFrom = -1;
        if (handoff.load (std::memory_order_acquire) == 1)
        {
            fadeFrom = activeSet.load (std::memory_order_relaxed);
            activeSet.store (1 - fadeFrom, std::memory_order_relaxed);
            handoff.store (2, std::memory_order_release); // the old slot is still read below
        }
        const int set = activeSet.load (std::memory_order_relaxed);

        for (int i = 0; i < 2 * P; ++i)
            work[(size_t) i] = { inFrame[(size_t) i], 0.0 };
        fft.forward (work.data());
        fdlPos = (fdlPos + maxParts - 1) % maxParts;
        std::copy (work.begin(), work.begin() + (P + 1), fdl.begin() + (std::ptrdiff_t) fdlPos * (P + 1));

        if (fadeFrom >= 0)
            accumulate (fadeFrom, accOld);
        accumulate (set, acc);

        toTime (acc);
        for (int i = 0; i < P; ++i)
            outBlock[(size_t) i] = (float) work[(size_t) (P + i)].re;

        if (fadeFrom >= 0)
        {
            toTime (accOld);
            for (int i = 0; i < P; ++i)
            {
                const double t = (double) (i + 1) / (double) P;
                outBlock[(size_t) i] = (float) ((1.0 - t) * work[(size_t) (P + i)].re + t * (double) outBlock[(size_t) i]);
            }
            handoff.store (0, std::memory_order_release);
        }

        std::copy (inFrame.begin() + P, inFrame.end(), inFrame.begin());
    }

    int P = 256, maxParts = 1;
    Fft fft;
    std::vector<Cpx> kernels[2];
    int numParts[2] = { 1, 1 };
    std::vector<Cpx> fdl, work, designWork, acc, accOld;
    std::vector<double> inFrame;
    std::vector<float> outBlock;
    int pos = 0, fdlPos = 0;
    std::atomic<int> activeSet { 0 };
    std::atomic<int> handoff { 0 }; // 0 idle, 1 new kernel ready, 2 audio thread cross-fading
};
} // namespace ofx::dsp
