// Officina EQ Match - measures a reference from an audio file on a background thread. GPLv3.
#pragma once

#include "EQMatchCurves.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <atomic>
#include <functional>

namespace ofx::eqmatch
{
class ReferenceLoader : private juce::Thread
{
public:
    enum State { kIdle = 0, kLoading, kDone, kFailed };
    enum Error { kNoError = 0, kCannotRead, kNoSignal };

    using ResultFn = std::function<void (const Curve&, float seconds, const juce::String& fileName)>;

    explicit ReferenceLoader (ResultFn onResult) : juce::Thread ("EQMatch file"), result (std::move (onResult)) {}
    ~ReferenceLoader() override { stopThread (10000); }

    /** Message thread. Cancels a load in progress. */
    void start (const juce::File& f)
    {
        stopThread (10000);
        file = f;
        state.store (kLoading);
        error.store (kNoError);
        progress.store (0.0f);
        startThread();
    }

    void cancel() { stopThread (10000); }

    int getState() const noexcept { return state.load(); }
    int getError() const noexcept { return error.load(); }
    float getProgress() const noexcept { return progress.load(); }

private:
    void fail (Error e)
    {
        error.store (e);
        state.store (kFailed);
    }

    void run() override
    {
        juce::AudioFormatManager manager;
        manager.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader (manager.createReaderFor (file));
        if (reader == nullptr || reader->sampleRate < 1000.0 || reader->numChannels < 1 || reader->lengthInSamples < 1)
            return fail (kCannotRead);

        const juce::int64 total = std::min<juce::int64> (reader->lengthInSamples, (juce::int64) (reader->sampleRate * kMaxFileSeconds));
        auto learner = std::make_unique<Learner>();
        learner->prepare (reader->sampleRate);
        juce::AudioBuffer<float> buffer (2, 16384);
        for (juce::int64 pos = 0; pos < total;)
        {
            if (threadShouldExit())
                return;
            const int len = (int) std::min<juce::int64> (buffer.getNumSamples(), total - pos);
            buffer.clear();
            if (! reader->read (&buffer, 0, len, pos, true, true))
                return fail (kCannotRead);
            const float* l = buffer.getReadPointer (0);
            const float* r = reader->numChannels > 1 ? buffer.getReadPointer (1) : l;
            for (int i = 0; i < len; ++i)
                learner->push (std::isfinite (l[i]) ? l[i] : 0.0f, std::isfinite (r[i]) ? r[i] : 0.0f);
            pos += len;
            progress.store ((float) ((double) pos / (double) total));
        }

        Curve curve;
        if (! learner->getCurve (curve))
            return fail (kNoSignal);
        if (threadShouldExit())
            return;
        result (curve, learner->getSeconds(), file.getFileName());
        progress.store (1.0f);
        state.store (kDone);
    }

    ResultFn result;
    juce::File file;
    std::atomic<int> state { kIdle }, error { kNoError };
    std::atomic<float> progress { 0.0f };
};
} // namespace ofx::eqmatch
