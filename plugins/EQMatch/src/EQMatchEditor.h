#pragma once

#include "EQMatchProcessor.h"

#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>

#include <memory>

namespace ofx::eqmatch
{
/** Source, reference and the resulting EQ curve. */
class MatchGraph : public juce::Component, private gui::LanguageAware
{
public:
    explicit MatchGraph (EQMatchProcessor& p);
    /** Call at the GUI rate. */
    void refresh();
    void paint (juce::Graphics&) override;

private:
    void languageChanged() override { repaint(); }
    juce::Rectangle<float> graph() const;
    juce::Path line (const Curve& db, float offset, float limit) const;

    EQMatchProcessor& proc;
    Curve source {}, reference {}, eq {};
    bool haveSource = false, haveReference = false;
    float offset = 0.0f;
    unsigned lastVersions[3] = { 0xffffffffu, 0xffffffffu, 0 };
};

/** Toggle button with a caption, the time learned and a progress bar. */
class LearnButton : public juce::Button, private gui::LanguageAware
{
public:
    LearnButton (gui::APVTS& state, const char* paramId, const juce::String& captionKey, juce::Colour accent);
    void setInfo (bool valid, float seconds) noexcept;
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;

    static juce::String formatTime (float seconds);

private:
    void languageChanged() override { repaint(); }

    juce::String captionKey;
    juce::Colour accent;
    bool haveCurve = false;
    float learned = 0.0f;
    int blink = 0;
    std::unique_ptr<gui::APVTS::ButtonAttachment> attachment;
};

/** Wrapped, read-only text. */
class TextBlock : public juce::Component
{
public:
    TextBlock() { setInterceptsMouseClicks (false, false); }
    void setText (const juce::String& t, juce::Colour c, float size);
    const juce::String& getText() const noexcept { return text; }
    void paint (juce::Graphics&) override;

private:
    juce::String text;
    juce::Colour colour = gui::theme::textDim;
    float fontSize = 11.0f;
};

class EQMatchEditor : public gui::OfxEditorBase, private gui::LanguageAware, private juce::Timer
{
public:
    explicit EQMatchEditor (EQMatchProcessor& processor);
    ~EQMatchEditor() override;

    /** One step of the meters, curves and texts (normally called by the timer). */
    void refresh();

private:
    void timerCallback() override { refresh(); }
    void languageChanged() override;
    void chooseFile();

    EQMatchProcessor& proc;
    gui::OfxHeaderBar header;
    MatchGraph graph;
    gui::OfxPanel learnPanel, shapePanel, rangePanel;
    LearnButton learnSource, learnReference;
    juce::TextButton clearSource, clearReference, swapButton, loadButton;
    TextBlock fileLine, hint;
    gui::OfxKnob amount, smoothing, maxGain, lowFreq, highFreq, outGain;
    gui::OfxToggle levelMatch;
    gui::OfxChoice phase;
    gui::OfxMeter meterIn, meterOut;
    std::unique_ptr<juce::FileChooser> chooser;
};
} // namespace ofx::eqmatch
