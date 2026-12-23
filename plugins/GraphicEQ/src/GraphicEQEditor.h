#pragma once

#include "GraphicEQProcessor.h"

#include <ofx/gui/GraphScale.h>
#include <ofx/gui/LanguageAware.h>
#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>
#include <ofx/gui/ValueBox.h>

#include <memory>
#include <vector>

namespace ofx::graphiceq
{
/** Response curve of the shown slider set (and, dimmed, of the other one). */
class ResponseDisplay : public juce::Component
{
public:
    explicit ResponseDisplay (GraphicEQProcessor& processor);
    void setShownSet (int set);
    /** Re-reads the parameters; repaints when they changed. */
    void refresh();
    void paint (juce::Graphics&) override;

private:
    float freqToX (double hz) const;
    float dbToY (double db) const;
    juce::Path buildPath (int set, bool& anyMovement) const;

    GraphicEQProcessor& proc;
    Settings settings;
    int shown = 0;
    bool valid = false;
    juce::Path pathShown, pathOther;
    gui::LogScale freqScale { 20.0, 20000.0 };
};

/** The faders of the bands in use, each with its gain and an editable frequency box; rebinds to the
    other parameter set on request. */
class SliderBank : public juce::Component
{
public:
    explicit SliderBank (GraphicEQProcessor& processor);
    void bind (int set);
    void setRangeDb (int rangeDb);
    /** Shows the bands in use; call it when the settings change. */
    void update (const Settings& settings);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    juce::Rectangle<int> cell (int band) const;

    juce::AudioProcessorValueTreeState& state;
    gui::ValueSlider sliders[kMaxBands];
    std::unique_ptr<gui::ValueBox> freqBoxes[kMaxBands];
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachments[kMaxBands];
    int boundSet = -1, rangeDb = 12, count = 0;
};

class GraphicEQEditor : public gui::OfxEditorBase, private gui::LanguageAware, private juce::Timer
{
public:
    explicit GraphicEQEditor (GraphicEQProcessor& processor);
    ~GraphicEQEditor() override;

    void refreshFromMeters();

private:
    void languageChanged() override;
    void timerCallback() override;
    void showSet (int set);
    void updateTexts();
    void showBandCount (int count);

    GraphicEQProcessor& proc;
    gui::OfxHeaderBar header;
    ResponseDisplay display;
    SliderBank bank;

    gui::OfxChoice linkChoice, rangeChoice, qModeChoice;
    gui::OfxKnob qKnob, scaleKnob, outKnob, hpfKnob, lpfKnob;
    gui::OfxMeter inMeter, outMeter;
    juce::ComboBox countBox;
    juce::TextButton setAButton, setBButton, flattenButton, resetFreqButton;
    juce::Label countLabel, hintLabel, freqHintLabel;
    int shownSet = 0, shownLink = -1, shownRange = -1, shownCount = -1;
};
} // namespace ofx::graphiceq
