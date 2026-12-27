// OfficinaFX - an impulse response as a stereo convolver without latency. GPLv3.
#include <ofx/rig/IrSlot.h>

#include <ofx/rig/StreamResampler.h>

#include <ofx/dsp/PartitionedConvolver.h>

#include "SlotImpl.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <algorithm>
#include <cmath>

namespace ofx::rig
{
namespace
{
constexpr int kPartition = 128;
constexpr double kMaxSeconds = 1.0;
constexpr double kFadeSeconds = 0.005;

struct IrContent : detail::SlotContent
{
    std::vector<float> source; // mono, at its own rate
    double sourceRate = 48000.0;
    bool cut = false;

    std::vector<float> head; // first kPartition taps at the host rate, reversed (direct form, no latency)
    std::vector<float> history[2], tail;
    dsp::PartitionedConvolver convolver[2]; // the rest of the response, which starts kPartition samples later
    int position = 0, blockSize = 1;
    bool hasTail = false;

    /** The response at the host rate, with sum h^2 = 1 as measured at 48 kHz. */
    std::vector<double> design (double hostRate) const
    {
        const int sourceLength = (int) source.size();
        const int length = std::max (1, (int) std::llround ((double) sourceLength * hostRate / sourceRate));
        std::vector<float> resampled;
        if (std::llround (hostRate) == std::llround (sourceRate))
            resampled = source;
        else
        {
            StreamResampler converter;
            const int pad = (int) std::ceil (64.0 * std::max (1.0, sourceRate / hostRate)) + 64;
            converter.prepare (sourceRate, hostRate, sourceLength + pad);
            converter.push (source.data(), sourceLength);
            const std::vector<float> zeros ((size_t) pad, 0.0f);
            converter.push (zeros.data(), pad);
            resampled.assign ((size_t) std::min (length, converter.available()), 0.0f);
            converter.pull (resampled.data(), (int) resampled.size());
        }

        std::vector<double> taps (resampled.begin(), resampled.end());
        taps.resize (std::min (taps.size(), (size_t) std::ceil (kMaxSeconds * hostRate)));
        if (cut)
        {
            const int fade = std::min ((int) taps.size(), (int) std::lround (kFadeSeconds * hostRate));
            for (int i = 0; i < fade; ++i)
                taps[taps.size() - 1 - (size_t) i] *= (double) i / (double) fade;
        }
        double energy = 0.0;
        for (double t : taps)
            energy += t * t;
        energy *= hostRate / 48000.0;
        if (energy > 0.0)
            for (double& t : taps)
                t /= std::sqrt (energy);
        return taps;
    }

    void prepare (double hostRate, int maxBlock) override
    {
        blockSize = std::max (1, maxBlock);
        const auto taps = design (hostRate);
        head.assign ((size_t) kPartition, 0.0f);
        for (int i = 0; i < std::min (kPartition, (int) taps.size()); ++i)
            head[(size_t) (kPartition - 1 - i)] = (float) taps[(size_t) i];
        hasTail = (int) taps.size() > kPartition;
        if (hasTail)
            for (auto& c : convolver)
            {
                const int rest = (int) taps.size() - kPartition;
                c.prepare (kPartition, rest);
                c.setKernelImmediate (taps.data() + kPartition, rest);
            }
        for (auto& h : history)
            h.assign ((size_t) (2 * kPartition), 0.0f);
        tail.assign ((size_t) blockSize, 0.0f);
        position = 0;
    }

    void reset() noexcept override
    {
        for (auto& h : history)
            std::fill (h.begin(), h.end(), 0.0f);
        if (hasTail)
            for (auto& c : convolver)
                c.reset();
        position = 0;
    }

    void processChannel (int ch, float* data, int n) noexcept
    {
        for (int i = 0; i < n; ++i)
            if (! std::isfinite (data[i]))
                data[i] = 0.0f;
        if (hasTail)
            convolver[ch].process (data, tail.data(), n);

        float* h = history[ch].data();
        int pos = position;
        for (int i = 0; i < n; ++i)
        {
            h[pos] = h[pos + kPartition] = data[i]; // written twice: the last kPartition samples are contiguous
            const float* x = h + pos + 1;
            double acc = hasTail ? (double) tail[(size_t) i] : 0.0;
            for (int k = 0; k < kPartition; ++k)
                acc += (double) head[(size_t) k] * (double) x[k];
            data[i] = (float) acc;
            pos = pos + 1 == kPartition ? 0 : pos + 1;
        }
    }

    void process (float* l, float* r, int numSamples) noexcept override
    {
        for (int start = 0; start < numSamples; start += blockSize)
        {
            const int n = std::min (blockSize, numSamples - start);
            processChannel (0, l + start, n);
            if (r != nullptr)
                processChannel (1, r + start, n);
            position = (position + n) % kPartition;
        }
    }
};

std::unique_ptr<detail::SlotContent> loadIrContent (const juce::File& file)
{
    if (! file.hasFileExtension ("wav;aif;aiff;flac;ogg"))
        return nullptr;
    juce::AudioFormatManager manager;
    manager.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (manager.createReaderFor (file));
    if (reader == nullptr || reader->lengthInSamples <= 0 || reader->sampleRate < 1000.0 || reader->sampleRate > 768000.0
        || reader->numChannels == 0)
        return nullptr;

    auto content = std::make_unique<IrContent>();
    content->sourceRate = reader->sampleRate;
    const auto limit = (juce::int64) std::ceil (kMaxSeconds * reader->sampleRate);
    content->cut = reader->lengthInSamples > limit;
    const int length = (int) std::min (reader->lengthInSamples, limit);
    const int channels = (int) std::min (reader->numChannels, 8u);
    juce::AudioBuffer<float> buffer (channels, length);
    buffer.clear();
    if (! reader->read (&buffer, 0, length, 0, true, channels > 1))
        return nullptr;

    content->source.assign ((size_t) length, 0.0f);
    double energy = 0.0;
    for (int i = 0; i < length; ++i)
    {
        float sum = 0.0f;
        for (int ch = 0; ch < channels; ++ch)
            sum += buffer.getSample (ch, i) / (float) channels;
        content->source[(size_t) i] = std::isfinite (sum) ? sum : 0.0f;
        energy += (double) content->source[(size_t) i] * content->source[(size_t) i];
    }
    if (! (energy > 1.0e-12) || ! std::isfinite (energy))
        return nullptr;
    return content;
}
} // namespace

struct IrSlot::Impl
{
    juce::SharedResourcePointer<detail::SlotLoaderThread> thread;
    std::shared_ptr<detail::SlotCore> core;
    IrSlot* owner = nullptr;
};

IrSlot::IrSlot() : impl (std::make_shared<Impl>())
{
    detail::initialiseSlot (*this, impl, [] (const juce::File& f) { return loadIrContent (f); });
}

IrSlot::~IrSlot() { impl->owner = nullptr; }

void IrSlot::setFile (const juce::File& file)
{
    impl->core->setFile (file);
    impl->thread->wake();
}

void IrSlot::clearFile() { setFile ({}); }
juce::File IrSlot::getFile() const { return impl->core->getFile(); }
IrSlot::Status IrSlot::getStatus() const { return impl->core->getStatus(); }
void IrSlot::prepare (double hostRate, int maxBlockSize) { impl->core->prepare (hostRate, maxBlockSize); }
bool IrSlot::waitUntilLoaded (int timeoutMs) const { return impl->core->waitUntilLoaded (timeoutMs); }
void IrSlot::reset() noexcept { impl->core->reset(); }
void IrSlot::process (float* left, float* right, int numSamples) noexcept { impl->core->process (left, right, numSamples); }
int IrSlot::getLatency() const noexcept { return 0; }
} // namespace ofx::rig
