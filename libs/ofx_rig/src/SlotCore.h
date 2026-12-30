// OfficinaFX - what NamSlot and IrSlot share: file state, loader thread, lock-free swap with fades. GPLv3.
#pragma once

#include <ofx/rig/SlotStatus.h>

#include <juce_events/juce_events.h>

#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <vector>

namespace ofx::rig::detail
{
/** Loaded content of a slot. */
struct SlotContent
{
    virtual ~SlotContent() = default;
    /** Allocates for a host rate and block size (never on the audio thread). */
    virtual void prepare (double hostRate, int maxBlock) = 0;
    virtual void reset() noexcept = 0;
    /** In place, right may be nullptr. */
    virtual void process (float* left, float* right, int numSamples) noexcept = 0;
    virtual int latency() const noexcept { return 0; }
    /** True once after a fault that only loading the file again can repair. */
    virtual bool takeFault() noexcept { return false; }
};

class SlotCore
{
public:
    /** Returns nullptr if the file cannot be used. */
    using Loader = std::function<std::unique_ptr<SlotContent> (const juce::File&)>;

    SlotCore (Loader loader, std::function<void()> changed);
    ~SlotCore();

    // non-audio threads
    void setFile (const juce::File& file);
    juce::File getFile() const;
    SlotStatus getStatus() const;
    void prepare (double hostRate, int maxBlock);
    bool waitUntilLoaded (int timeoutMs) const;
    int getLatency() const noexcept { return latency.load(); }

    // audio thread
    void reset() noexcept;
    void process (float* left, float* right, int numSamples) noexcept;

    /** Loader thread: loads what is wanted and deletes what the audio thread gave back. */
    void service();

private:
    struct Node
    {
        std::unique_ptr<SlotContent> content; // nullptr: pass through
    };

    std::unique_ptr<Node> load (const juce::File& file, double rate, int block, SlotStatus& result) const;
    void publish (std::unique_ptr<Node> node);
    void collect() noexcept;

    Loader loader;
    std::function<void()> changed;

    mutable std::mutex lock; // guards the five values below
    juce::File file;
    SlotStatus status = SlotStatus::None;
    std::uint64_t wanted = 0, done = 0;
    double hostRate = 48000.0;
    int maxBlockSize = 512;

    std::mutex loadLock; // one load (or prepare) at a time

    std::atomic<Node*> pending { nullptr };
    std::atomic<Node*> retired[4] {};
    std::atomic<int> latency { 0 };
    std::atomic<bool> reloadRequested { false };

    // audio thread (and prepare, which does not overlap it)
    Node* current = nullptr;
    Node* next = nullptr; // taken from pending, waiting for the fade out
    int fadeLength = 480, fadePosition = 480;
    bool fadingOut = false;
};

/** The single loader thread shared by all the slots of the process (hold it in a juce::SharedResourcePointer). */
class SlotLoaderThread : private juce::Thread
{
public:
    SlotLoaderThread();
    ~SlotLoaderThread() override;
    void add (const std::shared_ptr<SlotCore>& core);
    void wake() { notify(); }

private:
    void run() override;

    std::mutex lock;
    std::vector<std::weak_ptr<SlotCore>> cores;
};
} // namespace ofx::rig::detail
