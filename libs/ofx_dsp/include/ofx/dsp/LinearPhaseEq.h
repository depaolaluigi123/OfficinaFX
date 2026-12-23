// OfficinaFX - linear-phase FIR engine built from an arbitrary magnitude response. GPLv3.
#pragma once

#include <ofx/dsp/Fft.h>
#include <ofx/dsp/PartitionedConvolver.h>

#include <functional>
#include <memory>
#include <vector>

namespace ofx::dsp
{
/** Multi-channel linear-phase filter. The kernel (a symmetric FIR) is designed from a magnitude
    function by frequency sampling + Blackman-Harris window. Designing never touches the audio
    thread: setMagnitudeResponse() runs on the caller's thread (GUI/timer/background), writes into a
    spare kernel slot and the audio thread swaps to it, cross-fading over one partition, without
    allocation or locks (see PartitionedConvolver).

    Quality trades latency and low-frequency resolution:
      Low    1023 taps, latency  767 samples        Medium 2047 taps, latency 1535
      High   4095 taps, latency 3071                Max   16383 taps, latency 10239 */
class LinearPhaseEq
{
public:
    enum class Quality { Low, Medium, High, Max };
    using MagnitudeFn = std::function<double (double hz)>;

    static int numTaps (Quality q) noexcept
    {
        switch (q)
        {
            case Quality::Low: return 1023;
            case Quality::Medium: return 2047;
            case Quality::High: return 4095;
            default: return 16383;
        }
    }

    static int partitionFor (Quality q) noexcept
    {
        switch (q)
        {
            case Quality::Low: return 256;
            case Quality::Medium: return 512;
            case Quality::High: return 1024;
            default: return 2048;
        }
    }

    /** Allocates; not for the audio thread. Starts as a flat (pass-through) filter. */
    void prepare (double sampleRate, int numChannels, Quality q)
    {
        fs = sampleRate;
        taps = numTaps (q);
        const int partition = partitionFor (q);
        convolvers.clear();
        for (int ch = 0; ch < numChannels; ++ch)
        {
            convolvers.push_back (std::make_unique<PartitionedConvolver>());
            convolvers.back()->prepare (partition, taps);
        }
        latency = partition + (taps - 1) / 2;
        int order = 0;
        while ((1 << order) < 2 * taps)
            ++order;
        designFft.setOrder (order);
        designBuffer.assign ((size_t) designFft.size(), Cpx {});
        kernel.assign ((size_t) taps, 0.0);
        std::vector<double> delta ((size_t) taps, 0.0);
        delta[(size_t) ((taps - 1) / 2)] = 1.0;
        for (auto& c : convolvers)
            c->setKernelImmediate (delta.data(), taps);
    }

    int getLatencySamples() const noexcept { return latency; }
    int getNumTaps() const noexcept { return taps; }
    bool isIdle() const noexcept
    {
        for (auto& c : convolvers)
            if (! c->isIdle())
                return false;
        return true;
    }

    void reset() noexcept
    {
        for (auto& c : convolvers)
            c->reset();
    }

    /** Designs the filter whose magnitude at `hz` is magnitudeAt(hz) (linear gain, evaluated on the
        FFT grid from 0 Hz to Nyquist) and hands it to the audio thread. Returns false if the
        previous kernel has not been picked up yet (retry later; nothing is changed). */
    bool setMagnitudeResponse (const MagnitudeFn& magnitudeAt)
    {
        if (! isIdle())
            return false;
        const int n = designFft.size();
        for (int k = 0; k <= n / 2; ++k)
        {
            const double m = std::max (0.0, magnitudeAt (fs * k / n));
            designBuffer[(size_t) k] = { m, 0.0 };
            if (k > 0 && k < n / 2)
                designBuffer[(size_t) (n - k)] = { m, 0.0 };
        }
        designFft.inverse (designBuffer.data());
        const int centre = (taps - 1) / 2;
        for (int i = 0; i < taps; ++i)
            kernel[(size_t) i] = designBuffer[(size_t) ((i - centre + n) % n)].re * blackmanHarris (i, taps);
        return setKernel (kernel);
    }

    /** Uses an explicit symmetric FIR (length numTaps()) */
    bool setKernel (const std::vector<double>& fir)
    {
        if (! isIdle())
            return false;
        for (auto& c : convolvers)
            c->submitKernel (fir.data(), (int) fir.size());
        return true;
    }

    /** In-place processing of numChannels channels. */
    void process (float* const* channels, int numSamples) noexcept
    {
        for (size_t ch = 0; ch < convolvers.size(); ++ch)
            convolvers[ch]->process (channels[ch], channels[ch], numSamples);
    }

private:
    double fs = 44100.0;
    int taps = 1023, latency = 0;
    std::vector<std::unique_ptr<PartitionedConvolver>> convolvers;
    Fft designFft;
    std::vector<Cpx> designBuffer;
    std::vector<double> kernel;
};
} // namespace ofx::dsp
