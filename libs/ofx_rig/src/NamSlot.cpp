// OfficinaFX - a .nam model as a stereo processor: resampling, level matching and the second channel. GPLv3.
#include <ofx/rig/NamSlot.h>

#include <ofx/rig/NamEngine.h>
#include <ofx/rig/StreamResampler.h>

#include "SlotImpl.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace ofx::rig
{
namespace
{
constexpr double kTargetLoudnessDb = -18.0;
constexpr double kDcBlockHz = 5.0; // many models add a small constant offset
constexpr int kWakeSamples = 8192;
constexpr int kWakeFadeSamples = 1024;

/** First order high-pass at kDcBlockHz. */
struct DcBlocker
{
    double coef = 0.0, low = 0.0;
    void prepare (double rate) noexcept { coef = std::tan (3.14159265358979 * kDcBlockHz / rate); coef /= 1.0 + coef; }
    float process (float x) noexcept
    {
        const double v = (x - low) * coef;
        const double y = low + v; // trapezoidal integrator
        low = y + v;
        if (std::abs (low) < 1.0e-15)
            low = 0.0;
        return (float) (x - y);
    }
};

struct NamContent : detail::SlotContent
{
    // While both inputs are identical the right model sleeps and the left output is copied.
    enum class Right { Running, Sleeping, Waking, Fading };

    std::unique_ptr<NamEngine> engine[2];
    RoundTripResampler resampler[2];
    DcBlocker dcBlocker[2];
    std::vector<float> clean[2], rightOut;
    float gain = 1.0f;
    Right right = Right::Running;
    std::int64_t equalSamples = 0, sleepAfter = 48000;
    int counter = 0, blockSize = 1;
    bool fault = false;

    void prepare (double hostRate, int maxBlock) override
    {
        blockSize = std::max (1, maxBlock);
        sleepAfter = std::llround (hostRate);
        for (int ch = 0; ch < 2; ++ch)
        {
            resampler[ch].prepare (hostRate, engine[ch]->sampleRate(), blockSize);
            engine[ch]->prepare (resampler[ch].getMaxModelBlock());
            dcBlocker[ch].prepare (hostRate);
            clean[ch].assign ((size_t) blockSize, 0.0f);
        }
        rightOut.assign ((size_t) blockSize, 0.0f);
        reset();
    }

    void reset() noexcept override
    {
        for (auto& r : resampler)
            r.reset();
        for (auto& d : dcBlocker)
            d.low = 0.0;
        right = Right::Running;
        equalSamples = 0;
        counter = 0;
    }

    int latency() const noexcept override { return resampler[0].getLatency(); }

    bool takeFault() noexcept override
    {
        const bool f = fault;
        fault = false;
        return f;
    }

    void run (int ch, const float* input, float* output, int n) noexcept
    {
        resampler[ch].process (input, output, n, [this, ch] (float* x, int m)
        {
            if (! engine[ch]->process (x, x, m))
                fault = true;
        });
        for (int i = 0; i < n; ++i)
            output[i] = gain * dcBlocker[ch].process (output[i]);
    }

    static void sanitise (const float* in, float* out, int n) noexcept
    {
        for (int i = 0; i < n; ++i)
            out[i] = std::isfinite (in[i]) ? in[i] : 0.0f;
    }

    void processBlock (float* l, float* r, int n) noexcept
    {
        sanitise (l, clean[0].data(), n);
        if (r == nullptr)
        {
            right = Right::Sleeping;
            run (0, clean[0].data(), l, n);
            return;
        }
        sanitise (r, clean[1].data(), n);

        const bool equal = std::memcmp (clean[0].data(), clean[1].data(), sizeof (float) * (size_t) n) == 0;
        equalSamples = equal ? equalSamples + n : 0;
        if (right == Right::Sleeping && ! equal)
        {
            right = Right::Waking;
            counter = 0;
            dcBlocker[1] = dcBlocker[0];
            resampler[1].copyStateFrom (resampler[0]); // same history: the inputs were equal
        }
        else if (right == Right::Running && equalSamples >= sleepAfter)
            right = Right::Sleeping;

        if (right == Right::Sleeping)
        {
            run (0, clean[0].data(), l, n);
            std::copy (l, l + n, r);
            return;
        }

        run (0, clean[0].data(), l, n);
        run (1, clean[1].data(), rightOut.data(), n);
        for (int i = 0; i < n; ++i)
        {
            if (right == Right::Waking)
            {
                r[i] = l[i];
                if (++counter == kWakeSamples)
                {
                    right = Right::Fading;
                    counter = 0;
                }
            }
            else if (right == Right::Fading)
            {
                const float t = (float) (counter + 1) / (float) kWakeFadeSamples;
                r[i] = l[i] + t * (rightOut[(size_t) i] - l[i]);
                if (++counter == kWakeFadeSamples)
                    right = Right::Running;
            }
            else
                r[i] = rightOut[(size_t) i];
        }
    }

    void process (float* l, float* r, int numSamples) noexcept override
    {
        for (int start = 0; start < numSamples; start += blockSize)
            processBlock (l + start, r != nullptr ? r + start : nullptr, std::min (blockSize, numSamples - start));
    }
};

std::unique_ptr<detail::SlotContent> loadNamContent (const juce::File& file)
{
    auto content = std::make_unique<NamContent>();
    juce::String error;
    for (auto& engine : content->engine)
    {
        engine = NamEngine::load (file, error);
        if (engine == nullptr)
            return nullptr;
    }
    if (const auto loudness = content->engine[0]->loudnessDb())
        if (std::isfinite (*loudness))
            content->gain = (float) std::pow (10.0, juce::jlimit (-30.0, 30.0, kTargetLoudnessDb - *loudness) / 20.0);
    return content;
}
} // namespace

struct NamSlot::Impl
{
    juce::SharedResourcePointer<detail::SlotLoaderThread> thread;
    std::shared_ptr<detail::SlotCore> core;
    NamSlot* owner = nullptr;
};

NamSlot::NamSlot() : impl (std::make_shared<Impl>())
{
    detail::initialiseSlot (*this, impl, [] (const juce::File& f) { return loadNamContent (f); });
}

NamSlot::~NamSlot() { impl->owner = nullptr; }

void NamSlot::setFile (const juce::File& file)
{
    impl->core->setFile (file);
    impl->thread->wake();
}

void NamSlot::clearFile() { setFile ({}); }
juce::File NamSlot::getFile() const { return impl->core->getFile(); }
NamSlot::Status NamSlot::getStatus() const { return impl->core->getStatus(); }
void NamSlot::prepare (double hostRate, int maxBlockSize) { impl->core->prepare (hostRate, maxBlockSize); }
bool NamSlot::waitUntilLoaded (int timeoutMs) const { return impl->core->waitUntilLoaded (timeoutMs); }
void NamSlot::reset() noexcept { impl->core->reset(); }
void NamSlot::process (float* left, float* right, int numSamples) noexcept { impl->core->process (left, right, numSamples); }
int NamSlot::getLatency() const noexcept { return impl->core->getLatency(); }
} // namespace ofx::rig
