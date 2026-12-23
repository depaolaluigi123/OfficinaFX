#pragma once

#include "NoiseProfileReductionProcessor.h"

#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>
#include <ofx/gui/UiKit.h>

#include <array>
#include <functional>
#include <memory>

namespace ofx::noiseprofilereduction
{
/** Colour of a point of the curve (the same on the graph, the strip and the panel). */
juce::Colour pointColour (int point0);

/** One line that tells what to do next. */
class HintLine : public juce::Component, private gui::LanguageAware
{
public:
    HintLine() { setInterceptsMouseClicks (false, false); }
    void setHint (const juce::String& key);
    const juce::String& getHint() const noexcept { return hintKey; }
    void paint (juce::Graphics&) override;

private:
    void languageChanged() override { repaint(); }
    juce::String hintKey;
};

/** Spectrum of the output, with the part being removed shaded above it, and the noise profile dashed.
    In Curve mode it also shows the curve of the points around a 0 dB line, with its own scale on the right:
    double click on empty space creates a point, double click on a node removes it, drag = frequency and gain,
    wheel = Q (as in the equaliser of the suite). In Treble mode it does not take the mouse. */
class AnalyzerView : public juce::Component, private gui::LanguageAware
{
public:
    explicit AnalyzerView (NoiseProfileReductionProcessor& processor);

    std::function<void (int)> onSelect;

    /** Call at the GUI rate. */
    void refresh();
    void setCurveMode (bool on);
    bool isCurveMode() const noexcept { return curveMode; }
    void setSelected (int point);
    int getSelected() const noexcept { return selected; }

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    // The gestures, also used by the tests (component coordinates).
    juce::Rectangle<float> plot() const;
    juce::Point<float> nodePosition (int point) const;
    int pointAt (juce::Point<float> p, float radius = 10.0f) const;
    /** Creates a bell at the position in the first free point and selects it; -1 if all 24 are on. */
    int addPointAt (juce::Point<float> p);
    void removePoint (int point);
    void beginDrag (int point);
    void dragTo (juce::Point<float> p);
    void endDrag();
    void wheelPoint (int point, float deltaY, bool reversed);
    int getRangeDb() const noexcept { return rangeDb; }
    void setRangeDb (int db);
    double xToFreq (float x) const;
    double yToDb (float y) const;
    float freqToX (double hz) const;
    float dbToY (double db) const;
    static juce::String noteName (double hz);

private:
    using Curve = std::array<float, kPoints>;

    void languageChanged() override { repaint(); }
    juce::Rectangle<float> graph() const;
    juce::Point<float> position (const Curve& db, int point) const;
    juce::Path line (const Curve& db) const;
    /** Area between a curve and a second one, or the bottom of the graph if there is none. */
    juce::Path area (const Curve& upper, const Curve* lower) const;
    void rebuildCurves();
    void paintCurveLayer (juce::Graphics& g);

    NoiseProfileReductionProcessor& proc;
    const AnalyzerData& data;
    Curve input, output, profile;
    unsigned lastFrames = 0;
    int idleTicks = 0;

    bool curveMode = false;
    CurveBand bands[kCurvePoints], shownBands[kCurvePoints];
    int selected = 0, dragging = -1, rangeDb = 30;
    bool hovering = false, curveDirty = true;
    double hoverHz = 1000.0, hoverDb = 0.0;
    juce::Rectangle<float> lastPlot;
    int lastRange = 0, lastSelected = -1;
    juce::Path curvePath, selectedPath;
    juce::ComboBox rangeBox;
};

/** 24 small cells: number, on / off dot and frequency; click = select, dot = on / off, double click = on / off. */
class PointStrip : public juce::Component
{
public:
    explicit PointStrip (NoiseProfileReductionProcessor& processor);
    std::function<void (int)> onSelect;
    void setSelected (int point);
    void refresh();
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

    int cellAt (juce::Point<int> p) const;
    juce::Rectangle<int> dotArea (int cell) const;

private:
    void toggle (int cell);

    NoiseProfileReductionProcessor& proc;
    CurveBand bands[kCurvePoints];
    int selected = 0;
};

/** Controls of the selected point; they are re-attached to the parameters of the point chosen. */
class PointPanel : public juce::Component, private gui::LanguageAware
{
public:
    explicit PointPanel (juce::AudioProcessorValueTreeState& state);
    ~PointPanel() override;
    void bind (int point);
    void refreshEnabled (const CurveBand& b);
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
    void bindKnob (Knob& k, int param, juce::Colour colour);

    juce::AudioProcessorValueTreeState& state;
    int point = 0;
    juce::ToggleButton onButton;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> onAttachment;
    Combo typeBox, slopeBox;
    Knob freq, gain, q;
};

class NoiseProfileReductionEditor : public gui::OfxEditorBase, private gui::LanguageAware, private juce::Timer
{
public:
    explicit NoiseProfileReductionEditor (NoiseProfileReductionProcessor& processor);
    ~NoiseProfileReductionEditor() override;

    /** One step of the meters and curves (normally called by the timer). */
    void refresh();

    AnalyzerView& getAnalyzerView() noexcept { return analyzer; }
    PointStrip& getStrip() noexcept { return strip; }
    HintLine& getHint() noexcept { return hint; }
    void selectPoint (int point);
    /** Switches every point off (one gesture per point). */
    void clearCurve();

private:
    void timerCallback() override { refresh(); }
    void languageChanged() override;
    void applyMode (bool curve);
    void showFileMenu();
    void chooseFile (bool save);

    NoiseProfileReductionProcessor& proc;
    gui::OfxHeaderBar header;
    AnalyzerView analyzer;
    PointStrip strip;
    HintLine hint;
    gui::OfxPanel noisePanel, cleanPanel, timePanel, shapePanel, meterPanel;
    gui::OfxChoice source, detail, listen;
    uikit::Segmented shapeSelect;
    PointPanel pointPanel;
    juce::TextButton learnButton, fileButton, clearButton;
    gui::OfxKnob threshold, reduction, attack, release, highFreq, highGain, highWidth;
    gui::OfxMeter removedMeter, outputMeter;
    std::unique_ptr<juce::FileChooser> chooser;
    int blink = 0, shownMode = -1;
};
} // namespace ofx::noiseprofilereduction
