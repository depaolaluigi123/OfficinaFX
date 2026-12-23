// OfficinaFX - pitch shifter: low-latency granular mode and high-quality phase-vocoder mode. GPLv3.
#pragma once

#include <ofx/dsp/FractionalDelay.h>
#include <ofx/dsp/Stft.h>

#include <vector>

namespace ofx::dsp
{
/** Mono pitch shifter, +-24 semitones.
      Granular       two read taps sweeping through a delay line, cross-faded with complementary
                     Hann windows. Latency about half a grain (~23 ms), cheap, a little rough on
                     sustained tones (good for live and creative use).
      PhaseVocoder   STFT with phase propagation and bin remapping (2048-point frames, 4x overlap by
                     default): latency = frame size, much cleaner on sustained material. Optional
                     formant preservation: the spectral envelope (cepstral smoothing) is divided out
                     before shifting and re-applied afterwards, so voices keep their vowel colour. */
class PitchShifter
{
public:
    enum class Mode { Granular, PhaseVocoder };

    void prepare (double sampleRate, Mode m, int frameOrder = 11, int overlap = 4)
    {
        fs = sampleRate;
        mode = m;
        if (mode == Mode::Granular)
        {
            grain = std::max (256.0, std::floor (0.046 * fs));
            searchRange = std::max (16, (int) (fs / 120.0));
            delay.prepare ((int) grain + 16 + searchRange + kCorrLen * 4 * kCorrStride);
        }
        else
        {
            stft.prepare (frameOrder, overlap);
            numBins = stft.getNumBins();
            const int N = stft.getFrameSize();
            lastPhase.assign ((size_t) numBins, 0.0);
            sumPhase.assign ((size_t) numBins, 0.0);
            trueBin.assign ((size_t) numBins, 0.0);
            mag.assign ((size_t) numBins, 0.0);
            synMag.assign ((size_t) numBins, 0.0);
            synBin.assign ((size_t) numBins, 0.0);
            envelope.assign ((size_t) numBins, 1.0);
            cepFft.setOrder (frameOrder);
            cep.assign ((size_t) N, Cpx {});
            lifter = std::max (8, (int) (fs / 800.0));
        }
        setSemitones (0.0);
        reset();
    }

    /** -24 .. +24 semitones (fractions allowed). */
    void setSemitones (double st) noexcept
    {
        semitones = std::clamp (st, -24.0, 24.0);
        ratio = std::pow (2.0, semitones / 12.0);
    }

    void setFormantPreserve (bool on) noexcept { formant = on; }

    int getLatencySamples() const noexcept
    {
        return mode == Mode::Granular ? (int) (grain * 0.5) : stft.getLatencySamples();
    }

    void reset() noexcept
    {
        delay.reset();
        phase = 0.0;
        prevP[0] = prevP[1] = 0.0;
        tapOffset[0] = tapOffset[1] = 0;
        stft.reset();
        std::fill (lastPhase.begin(), lastPhase.end(), 0.0);
        std::fill (sumPhase.begin(), sumPhase.end(), 0.0);
    }

    float process (float x) noexcept
    {
        if (mode == Mode::Granular)
            return processGranular (x);
        return stft.process (x, [this] (Cpx* bins, int count) { shiftFrame (bins, count); });
    }

private:
    float processGranular (float x) noexcept
    {
        delay.write ((double) x);
        const double p1 = phase, p2 = phase + 0.5 - std::floor (phase + 0.5);
        const double w1 = 0.5 - 0.5 * std::cos (kTwoPi * p1);
        const double w2 = 0.5 - 0.5 * std::cos (kTwoPi * p2);
        const double pn[2] = { p1, p2 };
        if (ratio != 1.0)
            for (int i = 0; i < 2; ++i)
                if (std::abs (pn[i] - prevP[i]) > 0.5) // this tap just started a new grain (its window is ~0)
                    alignTap (i, pn[i], pn[1 - i]);
        prevP[0] = p1;
        prevP[1] = p2;
        const double y = w1 * delay.read (2.0 + p1 * grain + tapOffset[0])
                         + w2 * delay.read (2.0 + p2 * grain + tapOffset[1]);
        delay.advance();
        phase += (1.0 - ratio) / grain;
        phase -= std::floor (phase);
        return (float) y;
    }

    /** A tap that restarts its grain may begin up to `searchRange` samples further inside the delay line
        (never closer to the write head, so no extra latency is needed). The offset is the one whose recent
        output best matches (normalised correlation) the other tap's recent output, so that the two taps
        are phase-aligned when the cross-fade reaches the new grain. Bounded cost: searchRange x kCorrLen. */
    void alignTap (int tap, double pNew, double pOther) noexcept
    {
        const int dir = (1.0 - ratio) > 0.0 ? 1 : -1; // delay grows with time when ratio < 1
        const double dOther = 2.0 + pOther * grain + tapOffset[1 - tap];
        const double dNew = 2.0 + pNew * grain;
        int best = 0;
        double bestScore = -2.0;
        for (int off = 0; off <= searchRange; ++off)
        {
            double ab = 0.0, bb = 1.0e-9;
            for (int j = 0; j < kCorrLen; ++j)
            {
                const double back = (double) (j * kCorrStride) * ratio;
                const double a = delay.tapAt ((int) (dOther + back));
                const double b = delay.tapAt ((int) (dNew + dir * off + back));
                ab += a * b;
                bb += b * b;
            }
            const double score = ab / std::sqrt (bb);
            if (score > bestScore)
            {
                bestScore = score;
                best = off;
            }
        }
        tapOffset[tap] = dir * best;
    }

    // ---- phase vocoder
    void computeEnvelope (const Cpx* bins) noexcept
    {
        const int N = stft.getFrameSize();
        for (int k = 0; k < numBins; ++k)
        {
            const double m = std::hypot (bins[k].re, bins[k].im);
            cep[(size_t) k] = { std::log (m + 1.0e-9), 0.0 };
        }
        for (int k = 1; k < N / 2; ++k)
            cep[(size_t) (N - k)] = cep[(size_t) k];
        cepFft.inverse (cep.data());               // real cepstrum
        for (int q = 0; q < N; ++q)                // keep the slow (low-quefrency) part only
        {
            const int dist = std::min (q, N - q);
            const double w = dist < lifter ? 1.0 : 0.0;
            cep[(size_t) q] = { cep[(size_t) q].re * w, 0.0 };
        }
        cepFft.forward (cep.data());
        for (int k = 0; k < numBins; ++k)
            envelope[(size_t) k] = std::exp (std::min (cep[(size_t) k].re, 30.0));
    }

    void shiftFrame (Cpx* bins, int count) noexcept
    {
        const int N = stft.getFrameSize(), H = stft.getHopSize();
        const double expected = kTwoPi * H / N;
        if (formant)
            computeEnvelope (bins);

        std::fill (synMag.begin(), synMag.end(), 0.0);
        std::fill (synBin.begin(), synBin.end(), 0.0);

        for (int k = 0; k < count; ++k)
        {
            const double re = bins[k].re, im = bins[k].im;
            double m = std::hypot (re, im);
            const double ph = std::atan2 (im, re);
            double d = ph - lastPhase[(size_t) k] - expected * k;
            lastPhase[(size_t) k] = ph;
            d -= kTwoPi * std::round (d / kTwoPi);
            const double bin = k + d / expected; // true frequency of this component, in bins
            if (formant)
                m /= envelope[(size_t) k];

            const int target = (int) std::lround (k * ratio);
            if (target >= 0 && target < count)
            {
                synMag[(size_t) target] += m;
                synBin[(size_t) target] = bin * ratio;
            }
        }

        for (int k = 0; k < count; ++k)
        {
            double m = synMag[(size_t) k];
            if (formant)
                m *= envelope[(size_t) k];
            if (m <= 0.0)
            {
                bins[k] = {};
                sumPhase[(size_t) k] += expected * k; // keep the phase moving at the bin frequency
                continue;
            }
            sumPhase[(size_t) k] += expected * synBin[(size_t) k];
            sumPhase[(size_t) k] -= kTwoPi * std::floor (sumPhase[(size_t) k] / kTwoPi);
            bins[k] = { m * std::cos (sumPhase[(size_t) k]), m * std::sin (sumPhase[(size_t) k]) };
        }
    }

    double fs = 44100.0, semitones = 0.0, ratio = 1.0, grain = 2048.0, phase = 0.0;
    Mode mode = Mode::Granular;
    bool formant = false;
    FractionalDelay delay;
    static constexpr int kCorrLen = 96, kCorrStride = 2;
    int searchRange = 256;
    double prevP[2] { 0.0, 0.0 };
    int tapOffset[2] { 0, 0 };

    Stft stft;
    Fft cepFft;
    int numBins = 0, lifter = 50;
    std::vector<double> lastPhase, sumPhase, trueBin, mag, synMag, synBin, envelope;
    std::vector<Cpx> cep;
};
} // namespace ofx::dsp
