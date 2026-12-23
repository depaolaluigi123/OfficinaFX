// Officina Amp - reading of the cabinet impulse response: decoding, mono sum, resampling to the host rate, first 100 ms.
#pragma once

#include "AmpCabinet.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <algorithm>
#include <cmath>
#include <vector>

namespace ofx::amp
{
/** Windowed-sinc (Hann, 32 input samples wide) resampling of an impulse response from srcRate to dstRate; the sum of the taps
    (the gain at low frequencies) is preserved, content above the new Nyquist frequency is removed. */
inline std::vector<double> resampleTo (const std::vector<double>& in, double srcRate, double dstRate)
{
    if (in.empty() || std::abs (srcRate - dstRate) < 1.0e-6)
        return in;
    const double ratio = dstRate / srcRate;
    const size_t outLen = (size_t) std::max (1.0, std::floor ((double) in.size() * ratio));
    const double cut = std::min (1.0, ratio);
    constexpr int kHalf = 16;
    std::vector<double> out (outLen, 0.0);
    for (size_t j = 0; j < outLen; ++j)
    {
        const double t = (double) j / ratio;
        const long c = (long) std::floor (t);
        double acc = 0.0;
        for (long i = c - kHalf + 1; i <= c + kHalf; ++i)
        {
            if (i < 0 || i >= (long) in.size())
                continue;
            const double d = t - (double) i;
            const double w = 0.5 + 0.5 * std::cos (dsp::kPi * d / (double) (kHalf + 1));
            const double a = dsp::kPi * d * cut;
            const double s = std::abs (a) < 1.0e-9 ? 1.0 : std::sin (a) / a;
            acc += in[(size_t) i] * s * w;
        }
        out[j] = acc * cut / ratio; // the gain of the impulse response (the sum of its taps) stays what it was
    }
    return out;
}

/** Reads the first 100 ms of an audio file as a mono impulse response at hostRate (channels are averaged, no
    normalisation). False if the file is missing, not audio or empty. Not real-time safe. */
inline bool decodeImpulseResponse (const juce::File& file, double hostRate, std::vector<double>& taps)
{
    if (! file.existsAsFile())
        return false;
    juce::AudioFormatManager manager;
    manager.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (manager.createReaderFor (file));
    if (reader == nullptr || reader->lengthInSamples <= 0 || reader->sampleRate <= 0.0 || reader->numChannels == 0)
        return false;
    const double srcRate = reader->sampleRate;
    const int want = (int) std::min<juce::int64> (reader->lengthInSamples, (juce::int64) std::ceil ((kMaxIrSeconds + 0.004) * srcRate) + 64);
    const int channels = (int) std::min<unsigned int> (reader->numChannels, 8u);
    juce::AudioBuffer<float> buffer (channels, want);
    buffer.clear();
    if (! reader->read (&buffer, 0, want, 0, true, channels > 1))
        return false;
    std::vector<double> mono ((size_t) want, 0.0);
    for (int c = 0; c < channels; ++c)
    {
        const float* d = buffer.getReadPointer (c);
        for (int i = 0; i < want; ++i)
            mono[(size_t) i] += (double) d[i] / (double) channels;
    }
    taps = resampleTo (mono, srcRate, hostRate);
    const size_t keep = (size_t) std::ceil (kMaxIrSeconds * hostRate);
    if (taps.size() > keep)
        taps.resize (keep);
    for (auto& t : taps)
        if (! std::isfinite (t))
            t = 0.0;
    return ! taps.empty();
}
} // namespace ofx::amp
