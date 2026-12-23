// Officina Click Reducer - waveform display and per-section detector graphs. GPLv3.
#pragma once

#include "ClickReducerGraphData.h"

#include <ofx/core/Translations.h>
#include <ofx/gui/LanguageAware.h>
#include <ofx/gui/Theme.h>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace ofx::clickreducer
{
inline const juce::Colour kPopColour { 0xffd9b44a };
inline const juce::Colour kClickColour { 0xffd9584a };
inline const juce::Colour kCrackleColour { 0xff7aa7d6 };

/** Last 4 s of columns, filled by the editor from the FIFO (GUI thread only). */
class ColumnHistory
{
public:
    static constexpr int kColumns = 800; // 4 s

    ColumnHistory() : ring ((size_t) kColumns) {}

    /** Moves everything from the FIFO into the history (or drops it while frozen). Returns true if new data. */
    bool drain (ColumnFifo& fifo)
    {
        Column c;
        bool any = false;
        while (fifo.pop (c))
        {
            if (frozen)
                continue;
            ring[(size_t) (head % kColumns)] = c;
            ++head;
            any = true;
        }
        return any;
    }

    void setFrozen (bool f) noexcept { frozen = f; }
    bool isFrozen() const noexcept { return frozen; }
    int size() const noexcept { return (int) std::min<long long> (head, kColumns); }
    /** k = 0 is the oldest column held. */
    const Column& at (int k) const noexcept { return ring[(size_t) ((head - size() + k) % kColumns)]; }

private:
    std::vector<Column> ring;
    long long head = 0;
    bool frozen = false;
};

/** Scrolling waveform of the output, the removed part and the repaired events. */
class WaveView : public juce::Component, private gui::LanguageAware
{
public:
    explicit WaveView (const ColumnHistory& h);
    void paint (juce::Graphics&) override;
    void resized() override;
    juce::ToggleButton& getFreezeButton() noexcept { return freeze; }

private:
    void languageChanged() override;

    const ColumnHistory& history;
    juce::ToggleButton freeze;
};

enum class Kind { pop, click, crackle };

/** Detector level over its running mean, threshold line, peaks over it and repaired events. */
class DetectorView : public juce::Component
{
public:
    DetectorView (const ColumnHistory& h, juce::AudioProcessorValueTreeState& state, Kind k, const char* onId,
                  const char* thrId);
    void paint (juce::Graphics&) override;

private:
    const ColumnHistory& history;
    Kind kind;
    std::atomic<float>* onParam;
    std::atomic<float>* thrParam;
};
} // namespace ofx::clickreducer
