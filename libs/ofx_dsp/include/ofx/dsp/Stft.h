// OfficinaFX - streaming overlap-add STFT framework for spectral plugins. GPLv3.
#pragma once

#include <ofx/dsp/Fft.h>

#include <vector>

namespace ofx::dsp
{
/** Sample-by-sample STFT: analysis window -> FFT -> your callback -> IFFT -> synthesis window ->
    overlap-add. With a callback that does nothing the output equals the input delayed by
    getLatencySamples() (== frame size). No allocation after prepare().

        Stft stft;  stft.prepare (11, 4);                     // 2048-point frames, hop 512
        out = stft.process (in, [&] (Cpx* bins, int numBins)  // called once per hop, bins 0 .. N/2
        {
            for (int k = 0; k < numBins; ++k) bins[k].re *= 0.5, bins[k].im *= 0.5;
        });

    The callback may change the bins freely (the negative-frequency half is rebuilt by symmetry;
    the imaginary parts of bin 0 and bin N/2 are ignored). */
class Stft
{
public:
    /** frameOrder: log2 of the frame size (e.g. 11 = 2048). overlap: 2, 4 or 8 (hop = N / overlap). */
    void prepare (int frameOrder, int overlap = 4)
    {
        N = 1 << frameOrder;
        hop = N / std::max (2, overlap);
        fft.setOrder (frameOrder);
        window.resize ((size_t) N);
        makeHannWindow (window.data(), N);
        double sum = 0.0;
        for (int k = 0; k < N; k += hop)
            sum += window[(size_t) k] * window[(size_t) k];
        norm = 1.0 / sum;
        frame.assign ((size_t) N, Cpx {});
        inRing.assign ((size_t) N, 0.0);
        outRing.assign ((size_t) N, 0.0);
        reset();
    }

    int getFrameSize() const noexcept { return N; }
    int getHopSize() const noexcept { return hop; }
    int getNumBins() const noexcept { return N / 2 + 1; }
    int getLatencySamples() const noexcept { return N; }

    void reset() noexcept
    {
        std::fill (inRing.begin(), inRing.end(), 0.0);
        std::fill (outRing.begin(), outRing.end(), 0.0);
        inPos = outPos = hopCount = 0;
    }

    template <class FrameCallback>
    float process (float x, FrameCallback&& onFrame) noexcept
    {
        const float out = (float) outRing[(size_t) outPos];
        outRing[(size_t) outPos] = 0.0;
        outPos = (outPos + 1) % N;

        inRing[(size_t) inPos] = (double) x;
        inPos = (inPos + 1) % N;
        if (++hopCount >= hop)
        {
            hopCount = 0;
            runFrame (onFrame);
        }
        return out;
    }

private:
    template <class FrameCallback>
    void runFrame (FrameCallback& onFrame) noexcept
    {
        for (int i = 0; i < N; ++i)
            frame[(size_t) i] = { inRing[(size_t) ((inPos + i) % N)] * window[(size_t) i], 0.0 };
        fft.forward (frame.data());

        onFrame (frame.data(), N / 2 + 1);

        frame[0].im = 0.0;
        frame[(size_t) (N / 2)].im = 0.0;
        for (int k = 1; k < N / 2; ++k)
            frame[(size_t) (N - k)] = conj (frame[(size_t) k]);
        fft.inverse (frame.data());

        for (int i = 0; i < N; ++i)
            outRing[(size_t) ((outPos + i) % N)] += frame[(size_t) i].re * window[(size_t) i] * norm;
    }

    int N = 2048, hop = 512, inPos = 0, outPos = 0, hopCount = 0;
    double norm = 1.0;
    Fft fft;
    std::vector<double> window, inRing, outRing;
    std::vector<Cpx> frame;
};
} // namespace ofx::dsp
