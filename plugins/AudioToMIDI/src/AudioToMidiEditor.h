// OfficinaFX - Audio to MIDI: editor. GPLv3.
#pragma once

#include "AudioToMidiProcessor.h"

#include <ofx/gui/OfxControls.h>
#include <ofx/gui/OfxEditorBase.h>
#include <ofx/gui/OfxHeaderBar.h>
#include <ofx/gui/UiKit.h>

#include <functional>
#include <memory>

namespace ofx::a2m
{
/** Scrolling notes of the last seconds, keyboard at the left, name of what sounds now. */
class PianoRoll : public juce::Component, private gui::LanguageAware
{
public:
    explicit PianoRoll (AudioToMidiProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    /** The pitches sounding now, ascending. */
    std::vector<int> soundingNotes() const;
    juce::String currentName() const;

private:
    void languageChanged() override { repaint(); }
    AudioToMidiProcessor& proc;
};

/** Input level with the noise gate marked on it. */
class GateMeter : public juce::Component, private gui::LanguageAware
{
public:
    explicit GateMeter (AudioToMidiProcessor& p) : proc (p) {}
    void update();
    void paint (juce::Graphics&) override;

private:
    void languageChanged() override { repaint(); }
    AudioToMidiProcessor& proc;
    float level = -100.0f;
};

/** Text button that can be clicked, or dragged out to another program. */
class TakeButton : public juce::Component, private gui::LanguageAware
{
public:
    explicit TakeButton (const char* textKey) : key (textKey) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    std::function<void()> onClick, onDrag;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { dragged = false; }
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    void languageChanged() override { repaint(); }
    const char* key;
    bool dragged = false;
};

class AudioToMidiEditor : public gui::OfxEditorBase, private juce::Timer
{
public:
    explicit AudioToMidiEditor (AudioToMidiProcessor&);
    ~AudioToMidiEditor() override;

    static constexpr int kWidth = 980, kHeight = 700;

private:
    void timerCallback() override;
    void place (juce::Component& c, int x, int y, int w, int h);
    void saveFile();
    void dragFile();

    struct Captions : juce::Component, private gui::LanguageAware
    {
        explicit Captions (AudioToMidiProcessor& p) : proc (p) { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics&) override;
        void languageChanged() override { repaint(); }
        AudioToMidiProcessor& proc;
    };

    AudioToMidiProcessor& proc;
    gui::OfxHeaderBar header;
    PianoRoll roll;
    GateMeter meter;
    gui::OfxPanel source, detection, velocity, output, last;
    uikit::Segmented mode, instrument, response, velocityMode, audio;
    gui::OfxKnob rangeLow, rangeHigh, sensitivity, gate, minLength, retrigger, maxNotes, release, fixedVelocity, curve,
        dynamics, octave, semitone, bendRange, tuning, strength;
    gui::OfxChoice channel, midiTiming, quantise;
    gui::OfxToggle bend;
    TakeButton clear, drag, save;
    Captions captions;
    std::unique_ptr<juce::FileChooser> chooser;
};
} // namespace ofx::a2m
