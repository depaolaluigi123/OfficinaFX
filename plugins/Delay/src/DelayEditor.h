// Officina Delay - editor (base size 1000 x 640).
#pragma once

#include "DelayProcessor.h"
#include "DelayViews.h"

#include <ofx/gui/LanguageAware.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>

namespace ofx::delay
{
/** Push button with a translated caption. */
class TextActionButton : public juce::TextButton, private gui::LanguageAware
{
public:
    explicit TextActionButton (const juce::String& key) : textKey (key) { setButtonText (tr (textKey)); }

private:
    void languageChanged() override { setButtonText (tr (textKey)); }
    juce::String textKey;
};

class DelayEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit DelayEditor (DelayProcessor& processor);
    ~DelayEditor() override;

    /** Pulls the meter values and updates the visible page (30 Hz timer; public for snapshots). */
    void refreshFromMeters();

    /** Averages the intervals between taps (ms); returns <= 0 until two taps are known. */
    static double registerTap (std::vector<double>& history, double nowMs);

private:
    void timerCallback() override { refreshFromMeters(); }
    void showPage (int page);
    void tapPressed();

    DelayProcessor& proc;
    gui::OfxHeaderBar header;
    gui::OfxPanel delayPanel, tonePanel, stereoPanel, echoPanel, tapPanel, bandPanel;
    gui::OfxMeter inMeter, outMeter, duckMeter;
    EchoView echoView;
    TapTimeline timeline;
    TextActionButton tapButton;
    std::vector<std::unique_ptr<juce::Component>> controls;
    std::vector<juce::Component*> pages[3];
    int currentPage = -1;
    juce::Component* reverseToggle = nullptr;
    std::vector<double> tapHistory;
};
} // namespace ofx::delay
