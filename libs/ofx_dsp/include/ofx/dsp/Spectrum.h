// OfficinaFX - FFT analyser data producer (audio thread -> GUI, lock-free). GPLv3.
#pragma once

#include <ofx/dsp/Fft.h>

#include <atomic>
#include <vector>

namespace ofx::dsp
{
/** Single-producer / single-consumer analyser.
    Audio thread:  push() a block (mono, or the sum of L and R with pushStereo()). Never blocks;
                   if the GUI is too slow the excess samples are dropped.
    GUI thread:    update() (e.g. from a 30 Hz timer) drains the FIFO, runs a Hann-windowed FFT every
                   N/2 samples and updates the averaged spectrum and the peak-hold curve.
    Levels are in dBFS calibrated so that a full-scale sine reads 0 dB at its bin. */
class SpectrumAnalyser
{
public:
    /** Allocates (not for the audio thread). fftOrder 9..14. */
    void prepare (double sampleRate, int fftOrder = 11)
    {
        fs = sampleRate;
        order = fftOrder;
        N = 1 << fftOrder;
        fft.setOrder (fftOrder);
        window.resize ((size_t) N);
        makeHannWindow (window.data(), N);
        double sum = 0.0;
        for (double w : window)
            sum += w;
        calibration = 2.0 / sum;
        int cap = 1;
        while (cap < 8 * N)
            cap <<= 1;
        fifo.assign ((size_t) cap, 0.0f);
        fifoMask = (size_t) cap - 1;
        frame.assign ((size_t) N, 0.0f);
        work.assign ((size_t) N, Cpx {});
        const size_t bins = (size_t) N / 2 + 1;
        averagePower.assign (bins, 0.0);
        averageDb.assign (bins, -200.0f);
        peakDb.assign (bins, -200.0f);
        reset();
    }

    void reset() noexcept
    {
        readIndex.store (writeIndex.load());
        std::fill (frame.begin(), frame.end(), 0.0f);
        std::fill (averagePower.begin(), averagePower.end(), 0.0);
        std::fill (averageDb.begin(), averageDb.end(), -200.0f);
        std::fill (peakDb.begin(), peakDb.end(), -200.0f);
        primed = false;
    }

    /** 0 = no averaging (each frame replaces the previous), 0.9 = slow. */
    void setAveraging (double smoothing) noexcept { averaging = std::clamp (smoothing, 0.0, 0.999); }
    /** How fast the peak-hold curve falls, in dB per second (0 = hold forever). */
    void setPeakDecay (double dbPerSecond) noexcept { peakDecay = std::max (0.0, dbPerSecond); }

    // ---- audio thread
    void push (const float* data, int n) noexcept
    {
        if (fifo.empty())
            return;
        const size_t w = writeIndex.load (std::memory_order_relaxed);
        const size_t r = readIndex.load (std::memory_order_acquire);
        const size_t free = fifo.size() - (w - r);
        const size_t count = std::min ((size_t) n, free);
        for (size_t i = 0; i < count; ++i)
            fifo[(w + i) & fifoMask] = data[i];
        writeIndex.store (w + count, std::memory_order_release);
        dropped.fetch_add ((unsigned) ((size_t) n - count), std::memory_order_relaxed);
    }

    void pushStereo (const float* left, const float* right, int n) noexcept
    {
        float mono[256];
        for (int pos = 0; pos < n; pos += 256)
        {
            const int c = std::min (256, n - pos);
            for (int i = 0; i < c; ++i)
                mono[i] = 0.5f * (left[pos + i] + right[pos + i]);
            push (mono, c);
        }
    }

    // ---- GUI thread
    /** Returns true if at least one new FFT frame was computed. */
    bool update() noexcept
    {
        bool any = false;
        if (fifo.empty())
            return false;
        const int hop = N / 2;
        const double hopSeconds = hop / fs;
        for (;;)
        {
            const size_t w = writeIndex.load (std::memory_order_acquire);
            size_t r = readIndex.load (std::memory_order_relaxed);
            if (w - r < (size_t) hop)
                break;
            std::copy (frame.begin() + hop, frame.end(), frame.begin());
            for (int i = 0; i < hop; ++i)
                frame[(size_t) (hop + i)] = fifo[(r + (size_t) i) & fifoMask];
            readIndex.store (r + (size_t) hop, std::memory_order_release);
            analyse (hopSeconds);
            any = true;
        }
        return any;
    }

    int getNumBins() const noexcept { return N / 2 + 1; }
    int getFftSize() const noexcept { return N; }
    double binToHz (int bin) const noexcept { return bin * fs / N; }
    double getSampleRate() const noexcept { return fs; }
    unsigned getDroppedSamples() const noexcept { return dropped.load(); }

    /** Averaged spectrum in dB (numBins values). */
    const std::vector<float>& getSpectrumDb() const noexcept { return averageDb; }
    const std::vector<float>& getPeakHoldDb() const noexcept { return peakDb; }

private:
    void analyse (double hopSeconds) noexcept
    {
        for (int i = 0; i < N; ++i)
            work[(size_t) i] = { (double) frame[(size_t) i] * window[(size_t) i], 0.0 };
        fft.forward (work.data());
        const double decay = peakDecay * hopSeconds;
        for (int k = 0; k <= N / 2; ++k)
        {
            const double m = std::hypot (work[(size_t) k].re, work[(size_t) k].im) * calibration;
            const double p = m * m;
            auto& avg = averagePower[(size_t) k];
            avg = primed ? averaging * avg + (1.0 - averaging) * p : p;
            averageDb[(size_t) k] = (float) (avg < 1.0e-20 ? -200.0 : 10.0 * std::log10 (avg));
            const float db = (float) (p < 1.0e-20 ? -200.0 : 10.0 * std::log10 (p));
            peakDb[(size_t) k] = std::max (db, (float) (peakDb[(size_t) k] - decay));
        }
        primed = true;
    }

    double fs = 44100.0, calibration = 1.0, averaging = 0.6, peakDecay = 20.0;
    int order = 11, N = 2048;
    bool primed = false;
    Fft fft;
    std::vector<double> window, averagePower;
    std::vector<float> fifo, frame, averageDb, peakDb;
    std::vector<Cpx> work;
    size_t fifoMask = 0;
    std::atomic<size_t> writeIndex { 0 }, readIndex { 0 };
    std::atomic<unsigned> dropped { 0 };
};
} // namespace ofx::dsp
