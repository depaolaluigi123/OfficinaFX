// Officina Limiter - editor (base size 860 x 520).
#pragma once

#include "LimiterProcessor.h"

#include <ofx/gui/BandStrip.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>
#include <ofx/gui/TabBar.h>

#include <array>
#include <memory>
#include <vector>

namespace ofx::limiter
{
/** Tall vertical slider with a caption above and the value below, bound to a parameter. */
class VSlider : public juce::Component, private gui::LanguageAware
{
public:
    VSlider (juce::AudioProcessorValueTreeState& state, const juce::String& paramId, const juce::String& captionKey,
             juce::Colour accent);
    void resized() override;

private:
    void languageChanged() override { caption.setText (tr (captionKey), juce::dontSendNotification); }

    juce::String captionKey;
    juce::Label caption;
    gui::ValueSlider slider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

/** Scrolling history of the gain reduction (newest on the right). */
class ReductionHistory : public juce::Component, private gui::LanguageAware
{
public:
    ReductionHistory();
    void push (float reductionDb);
    void paint (juce::Graphics&) override;

private:
    void languageChanged() override { repaint(); }

    static constexpr int kSize = 240;
    std::array<float, kSize> values {};
    int writePos = 0;
};

class LimiterEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit LimiterEditor (LimiterProcessor& processor);
    ~LimiterEditor() override;

    void refreshFromMeters();

private:
    void timerCallback() override { refreshFromMeters(); }
    void showPage (int page);

    LimiterProcessor& proc;
    gui::OfxHeaderBar header;
    gui::TabBar tabs;
    gui::OfxPanel levelsPanel, historyPanel, characterPanel, ditherPanel, crossoverPanel;
    gui::OfxMeter inMeter, outMeter, grMeter;
    ReductionHistory history;
    juce::Label truePeakLabel;
    float truePeakDb = -100.0f;

    std::vector<std::unique_ptr<juce::Component>> controls;
    std::vector<std::unique_ptr<gui::BandStrip>> strips;
    std::vector<std::unique_ptr<gui::OfxMeter>> bandMeters;
    std::vector<juce::Component*> mainPage, bandsPage;
};
} // namespace ofx::limiter
