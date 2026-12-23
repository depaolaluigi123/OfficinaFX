#pragma once

#include "ParametricEQProcessor.h"

#include <ofx/gui/GraphScale.h>
#include <ofx/gui/LanguageAware.h>
#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>

#include <functional>
#include <memory>
#include <vector>

namespace ofx::parametriceq
{
juce::Colour bandColour (int band0);

/** Response curve + analyzer + draggable band nodes. Double click on empty space creates a band,
    double click on a node removes it, drag = frequency / gain, wheel = Q. */
class ParametricEQDisplay : public juce::Component
{
public:
    explicit ParametricEQDisplay (ParametricEQProcessor& processor);

    std::function<void (int)> onSelect;

    void setSelected (int band);
    int getSelected() const noexcept { return selected; }
    /** 30 Hz timer: reads parameters + analyzer, repaints. */
    void refresh();

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    /** Maps for tests / hit testing (component coordinates). */
    juce::Point<float> nodePosition (int band) const;
    int bandAt (juce::Point<float> p, float radius = 10.0f) const;
    static juce::String noteName (double hz);

private:
    juce::Rectangle<float> plot() const;
    float freqToX (double hz) const;
    double xToFreq (float x) const;
    float dbToY (double db) const;
    double yToDb (float y) const;
    float spectrumToY (float db) const;
    juce::Path spectrumPath (const std::vector<float>& db, double fs, bool closed) const;
    void rebuildCurves();
    void setParam (int band, int param, float realValue);
    void beginGestures (int band, bool begin);

    ParametricEQProcessor& proc;
    Snapshot snap;
    double fs = 44100.0;
    uint32_t lastGeneration = 0;
    juce::Rectangle<float> lastPlot;

    SectionSet sets[kNumBands];
    bool active[kNumBands] = {};
    juce::Path curvePath, selectedPath;
    std::vector<float> preDb, postDb;
    double preFs = 44100.0, postFs = 44100.0;

    gui::LogScale freqScale { 20.0, 20000.0 };
    int rangeDb = 18;
    juce::ComboBox rangeBox;

    int selected = 0, dragging = -1;
    bool hovering = false;
    double hoverHz = 1000.0;
};

/** 24 small cells: number, type, frequency; click = select, dot = on / off. */
class BandStrip : public juce::Component
{
public:
    explicit BandStrip (ParametricEQProcessor& processor);
    std::function<void (int)> onSelect;
    void setSelected (int band);
    void refresh();
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    int cellAt (juce::Point<int> p) const;
    ParametricEQProcessor& proc;
    Snapshot snap;
    int selected = 0;
};

/** Editor of the selected band. The controls are re-attached to the parameters of the band chosen. */
class BandPanel : public juce::Component, private gui::LanguageAware
{
public:
    explicit BandPanel (juce::AudioProcessorValueTreeState& state);
    ~BandPanel() override;
    void bind (int band);
    void refreshEnabled (const BandParams& bp);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Knob
    {
        juce::Label label;
        gui::ValueSlider slider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
        juce::String key;
    };
    struct Combo
    {
        juce::Label label;
        juce::ComboBox box;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
        juce::String key;
        juce::StringArray english;
    };

    void languageChanged() override;
    void fillCombo (Combo& c);

    juce::AudioProcessorValueTreeState& state;
    int band = 0;
    juce::ToggleButton onButton, dynButton;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> onAttachment, dynAttachment;
    Combo typeBox, slopeBox, placeBox;
    Knob freq, gain, q, thr, range, attack, release;
};

class ParametricEQEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit ParametricEQEditor (ParametricEQProcessor& processor);
    ~ParametricEQEditor() override;

    /** Called by tests / tools to fill the meters once. */
    void refreshFromMeters();

private:
    void timerCallback() override;
    void selectBand (int band);

    ParametricEQProcessor& proc;
    gui::OfxHeaderBar header;
    ParametricEQDisplay display;
    BandStrip strip;
    BandPanel bandPanel;
    gui::OfxPanel outPanel;

    gui::OfxChoice phaseChoice, qualityChoice, abChoice, analyzerChoice, speedChoice, rangeChoice, characterChoice;
    gui::OfxToggle autoGain, invL, invR;
    gui::OfxKnob inKnob, outKnob, scaleKnob, panKnob;
    gui::OfxMeter inMeter, outMeter;
    juce::TextButton copyButton;
    juce::Label noteLabel;
    int shownMode = -1, shownMono = -1;
};
} // namespace ofx::parametriceq
