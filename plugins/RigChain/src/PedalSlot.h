// OfficinaFX Rig Chain - one place of the chain: hosts a pedal whose type can change at any time. GPLv3.
#pragma once

#include "Pedal.h"

#include <juce_events/juce_events.h>

#include <atomic>
#include <functional>
#include <vector>

namespace ofx::rigchain
{
/** Threading: prepare()/reset() while processing is stopped, process() on the audio thread,
    the getters anywhere. A new type is built on a shared helper thread and handed over with atomic
    pointers (the old pedal goes back to the helper to be deleted); when rendering offline it is
    built at once. The change fades out and in through silence (10 ms each); switching off
    cross-fades to the dry signal delayed by the pedal latency, which therefore never depends on on/off. */
class PedalSlot : private juce::TimeSliceClient
{
public:
    using Factory = std::function<std::unique_ptr<Pedal> (int type)>;
    static constexpr int kMaxLatency = (1 << 14) - 1;

    explicit PedalSlot (Factory factory = createPedal);
    ~PedalSlot() override;

    void prepare (double sampleRate, int maxBlock, int type, bool on, const float* knobs, const dsp::HostTempo&);
    void reset() noexcept;
    void process (float* left, float* right, int numSamples, int type, bool on, const float* knobs,
                  const dsp::HostTempo&, bool offline) noexcept;

    int getType() const noexcept { return activeType.load(); }
    int getLatency() const noexcept { return activeLatency.load(); }
    float getTunerHz() const noexcept { return tuner.load(); }

private:
    struct Box
    {
        int type = Empty;
        std::unique_ptr<Pedal> pedal;
    };
    struct Loader : juce::TimeSliceThread
    {
        Loader() : juce::TimeSliceThread ("ofx pedal loader") { startThread(); }
        ~Loader() override { stopThread (2000); }
    };

    int useTimeSlice() override;
    std::unique_ptr<Box> build (int type) const;
    void adopt (Box* next) noexcept;
    void processSegment (float* l, float* r, int n, bool on, const float* knobs, const dsp::HostTempo&) noexcept;

    Factory factory;
    juce::SharedResourcePointer<Loader> loader;
    double fs = 44100.0;
    int blockSize = 512;
    bool prepared = false;

    // audio thread
    Box* current = nullptr;
    Box* pending = nullptr;
    float swapGain = 1.0f, onGain = 1.0f, step = 0.01f;
    bool asleep = false;
    int warmUp = 0;
    std::vector<float> ring[2], scratch[2];
    int ringPos = 0;

    // hand-over
    std::atomic<int> wanted { Empty }, published { Empty };
    std::atomic<bool> rebuild { false };
    std::atomic<Box*> ready { nullptr }, trash { nullptr };
    std::atomic<int> activeType { Empty }, activeLatency { 0 };
    std::atomic<float> tuner { 0.0f };

    JUCE_DECLARE_NON_COPYABLE (PedalSlot)
};
} // namespace ofx::rigchain
