// Officina ADT Sim - editor (base size 980 x 560).
#pragma once

#include "ADTSimProcessor.h"

#include <array>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>

namespace ofx::adtsim
{
class ADTSimEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit ADTSimEditor (ADTSimProcessor& processor);
    ~ADTSimEditor() override;

    /** Pulls the meter values and updates the visible page (30 Hz timer; public for snapshots). */
    void refreshFromMeters();

private:
    void timerCallback() override { refreshFromMeters(); }
    void showPage (int page);

    ADTSimProcessor& proc;
    gui::OfxHeaderBar header;
    gui::OfxPanel mainPanel;
    std::array<gui::OfxPanel, kNumVoices> voicePanels; // std::array: GCC 8 and 10 reject the initialisation of a plain array
    gui::OfxPanel directPanel, adtPanel, sourcePanel, copyPanel;
    gui::OfxMeter inMeter, outMeter;
    std::vector<std::unique_ptr<juce::Component>> controls;
    std::vector<juce::Component*> pages[2];
    int currentPage = -1;
};
} // namespace ofx::adtsim