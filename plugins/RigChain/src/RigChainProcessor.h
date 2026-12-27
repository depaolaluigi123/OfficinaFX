// OfficinaFX Rig Chain - processor: pedals -> amp -> send / return pedals -> cabinet. GPLv3.
#pragma once

#include "PedalSlot.h"
#include "RigChainIds.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/rig/IrSlot.h>
#include <ofx/rig/NamSlot.h>

#include <array>

namespace ofx::rigchain
{
enum Meter { kMeterInL = 0, kMeterInR, kMeterOutL, kMeterOutR };

/** Everything that travels with a pedal when it is moved. */
struct PedalData
{
    int type = Empty;
    bool on = true;
    std::array<float, kMaxKnobs> k = ofType (Empty).k;
    juce::File file;

    static PedalData ofType (int type); ///< a new pedal: on, the type's default knobs, no file
};

class RigChainProcessor : public core::OfxProcessor, private juce::Timer
{
public:
    RigChainProcessor();
    ~RigChainProcessor() override;

    core::PresetManager& getPresets() noexcept override { return presets; }
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    void setStateInformation (const void* data, int sizeInBytes) override;

    // ---- chain editing (message thread); positions 0..31
    PedalData getPedal (int position) const;
    /** Puts a new pedal at the position. False (nothing changes) if the section has no room for it. */
    bool insertPedal (int position, int type);
    /** The following pedals of the section move one place to the left. */
    void removePedal (int position);
    /** Takes the pedal at `from` and puts it before the one at `to` (also in the other section).
        False if there is nothing to move or the other section is full. */
    bool movePedal (int from, int to);
    /** Swaps with the neighbour in the same section (-1 = left, +1 = right). */
    bool movePedalBy (int position, int direction);
    /** To the end of the other section. */
    bool moveToOtherSection (int position);
    void setKnob (int position, int knob, float value01);
    /** Number of bands of a slider equaliser: the frequencies go back to Auto and the new sliders are
        put on the curve drawn by the old ones. */
    void setEqBands (int position, int bands);

    // ---- number of places of a section (0 = before the amp, 1 = send / return), message thread
    /** The chosen number, never less than the places in use. */
    int getPlaces (int section) const;
    /** Sum of the pedal widths up to the last pedal of the section. */
    int getUsedPlaces (int section) const;
    /** False (nothing changes) if the pedals of the section need more; else closes holes if needed. */
    bool setPlaces (int section, int places);
    /** Tempo of the host, as last seen by the audio thread. */
    double getHostBpm() const noexcept { return hostBpm.load(); }

    // ---- files (message thread)
    void setPedalFile (int position, const juce::File&);
    void setAmpFile (const juce::File&);
    /** .nam goes to a model slot, everything else to the impulse response slot. */
    void setCabFile (const juce::File&);
    juce::File getPedalFile (int position) const;
    juce::File getAmpFile() const;
    juce::File getCabFile() const;
    rig::SlotStatus getPedalFileStatus (int position) const { return pedalNam[(size_t) position].getStatus(); }
    rig::SlotStatus getAmpFileStatus() const { return ampNam.getStatus(); }
    rig::SlotStatus getCabFileStatus() const;
    /** Waits for the background loads (tests, offline). */
    bool waitUntilLoaded (int timeoutMs = 10000) const;

    float getTunerHz (int position) const noexcept { return slots[(size_t) position]->getTunerHz(); }
    /** Reports the latency of the chain to the host if it changed (message thread; also run by a timer,
        because host automation can change a pedal type from the audio thread). */
    void updateLatency();

private:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void onHostReset() noexcept override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;
    void timerCallback() override { updateLatency(); }

    int chainLatency() const noexcept;
    void readKnobs (int position, float* k) const noexcept;
    void readAmpKnobs (float* k) const noexcept;
    void writePedal (int position, const PedalData&);
    /** Sets the parameters added by version 2 so that a version 1 state sounds the same. */
    void migrateFromVersion1();
    void writeSection (int first, const std::array<PedalData, kPlaces>&);
    void setParam (const juce::String& id, float realValue);
    void storeFile (const juce::Identifier&, const juce::File&);
    juce::File storedFile (const juce::Identifier&) const;
    void syncFiles();

    core::PresetManager presets;

    std::array<rig::NamSlot, kPositions> pedalNam;
    rig::NamSlot ampNam, cabNam;
    rig::IrSlot cabIr;
    std::array<std::unique_ptr<PedalSlot>, kPositions> slots; // after the model slots they use
    std::unique_ptr<PedalSlot> amp;

    struct Place
    {
        std::atomic<float>*type = nullptr, *on = nullptr;
        std::array<std::atomic<float>*, kMaxKnobs> k {};
    };
    std::array<Place, kPositions> places;
    std::atomic<float>* ampOn = nullptr;
    std::atomic<float>* ampEqOn = nullptr;
    std::array<std::atomic<float>*, 5> ampKnobs {};
    std::atomic<double> hostBpm { 120.0 };
};
} // namespace ofx::rigchain
