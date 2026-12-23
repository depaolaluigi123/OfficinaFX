#pragma once

#include "StringResonatorProcessor.h"

#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/OfxMeter.h>

#include <functional>
#include <memory>
#include <vector>

namespace ofx::stringresonator
{
/** Six vertical strings that vibrate with the level of their voice; a click selects one. */
class StringView : public juce::Component
{
public:
    StringView (StringResonatorProcessor& p, juce::Colour accent);
    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void setLevels (const float* db); ///< GUI rate
    int getSelected() const noexcept { return selected; }
    std::function<void (int)> onSelect;

private:
    StringResonatorProcessor& proc;
    juce::Colour accent;
    int selected = 0;
    float amp[kVoices] = {}, phase[kVoices] = {};
    juce::Path pathMain, pathGhost;
};

/** Base size 780 x 430. */
class StringResonatorEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit StringResonatorEditor (StringResonatorProcessor& processor);
    ~StringResonatorEditor() override;

private:
    void timerCallback() override;
    void select (int k);

    StringResonatorProcessor& proc;
    gui::OfxHeaderBar header;
    gui::OfxPanel panelStrings, panelString, panelTuning, panelSound, panelMeters;
    StringView view;
    juce::Label selLabel;
    std::vector<std::unique_ptr<gui::OfxKnob>> noteKnobs, levelKnobs, panKnobs;
    gui::OfxKnob rootKnob, decayKnob, brightKnob, detuneKnob, lowCutKnob, mixKnob, outKnob;
    gui::OfxChoice chordChoice, modeChoice, polarityChoice;
    gui::OfxToggle midiToggle;
    gui::OfxMeter meterIn, meterOut;
    std::atomic<float>* pChord;
    std::atomic<float>* pMidi;
    int lastEnabled = -1;
};
} // namespace ofx::stringresonator
