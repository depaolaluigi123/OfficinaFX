// OfficinaFX Synth - the small controls and drawings of the editor. GPLv3.
#pragma once

#include "SynthProcessor.h"

#include <ofx/gui/OfxControls.h>

#include <functional>

namespace ofx::synth
{
/** A small knob: the name below, replaced by the value while it is touched or hovered. */
class MiniKnob : public juce::Component, private gui::LanguageAware
{
public:
    MiniKnob (SynthProcessor&, int index, const juce::String& labelKey, juce::Colour accent);
    void resized() override;
    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override { hover (true); }
    void mouseExit (const juce::MouseEvent&) override { hover (false); }

    /** The line under the dial: the name, or the value while touched, hovered or typed. */
    juce::String shownText() const;
    juce::String nameText() const { return tr (labelKey); }
    juce::String valueText() const;
    gui::ValueSlider& getSlider() noexcept { return slider; }

private:
    void languageChanged() override { repaint(); }
    void hover (bool over)
    {
        hovered = over;
        repaint();
    }

    juce::RangedAudioParameter* param = nullptr;
    juce::String labelKey;
    gui::ValueSlider slider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    bool hovered = false, dragging = false;
};

/** A rounded panel with a title and, when it has one, the switch of its section: the rest dims when off. */
class Section : public juce::Component, private gui::LanguageAware
{
public:
    Section (SynthProcessor&, juce::String titleKey, juce::Colour accent, int onParam = -1);
    ~Section() override;

    /** Adds a child that belongs to the section and places it (coordinates of the section). */
    void add (juce::Component&, int x, int y, int w, int h);
    void paint (juce::Graphics&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

    void setTitleKey (const juce::String& key)
    {
        titleKey = key;
        repaint();
    }
    /** Called when the title was dragged somewhere (position in the parent). */
    std::function<void (juce::Point<int>)> onDrop;
    static constexpr int kTitle = 22;

private:
    void languageChanged() override { repaint(); }
    void refresh (bool on);

    juce::String titleKey;
    juce::Colour accent;
    std::unique_ptr<juce::ToggleButton> power;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
    std::vector<juce::Component*> body;
    bool isOn = true, dragging = false;
};

/** A drawing that redraws itself when the values it depends on change. */
class Display : public juce::Component
{
public:
    Display (SynthProcessor& p, juce::Colour a) : proc (p), accent (a) { setInterceptsMouseClicks (false, false); }
    void refresh()
    {
        const double h = stamp();
        if (h != last)
        {
            last = h;
            repaint();
        }
    }
    void paint (juce::Graphics&) override;

protected:
    /** y in -1..1 (or 0..1 for the unipolar ones) of the curve at x in 0..1. */
    virtual double curve (double x) const = 0;
    virtual double stamp() const = 0;
    virtual bool unipolar() const { return false; }

    SynthProcessor& proc;
    juce::Colour accent;

private:
    double last = -1.0e9;
};

std::unique_ptr<Display> makeWaveDisplay (SynthProcessor&, juce::Colour, int oscillator);
std::unique_ptr<Display> makeFilterDisplay (SynthProcessor&, juce::Colour, int filter);
std::unique_ptr<Display> makeEnvDisplay (SynthProcessor&, juce::Colour, int envelope);
std::unique_ptr<Display> makeLfoDisplay (SynthProcessor&, juce::Colour, int lfo);

/** Five octaves that play with the mouse and light up with what sounds. */
class Keyboard : public juce::Component
{
public:
    explicit Keyboard (SynthProcessor& p) : proc (p) {}
    ~Keyboard() override { release(); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent& e) override { press (e); }
    void mouseDrag (const juce::MouseEvent& e) override { press (e); }
    void mouseUp (const juce::MouseEvent&) override { release(); }
    void refresh();
    /** Where a key is pressed: its lower part, clear of the neighbouring black keys. */
    juce::Point<float> pointFor (int note) const
    {
        const auto r = keyBounds (note);
        return { r.getCentreX(), r.getBottom() - 6.0f };
    }

    static constexpr int kFirst = 36, kLast = 96;

private:
    juce::Rectangle<float> keyBounds (int note) const;
    int noteAt (juce::Point<float>) const;
    void press (const juce::MouseEvent&);
    void release();

    SynthProcessor& proc;
    int held = -1;
    std::array<bool, 128> lit {};
};

/** One step of the arpeggiator: click changes note / tie / rest, the bar below sets the velocity. */
class ArpStep : public juce::Component, private gui::LanguageAware
{
public:
    ArpStep (SynthProcessor&, int step, juce::Colour accent);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void refresh();

private:
    void languageChanged() override { repaint(); }
    void setVelocity (float y);

    SynthProcessor& proc;
    int step;
    juce::Colour accent;
    juce::RangedAudioParameter *state, *velocity;
    bool editing = false;
    float shownState = -1.0f, shownVelocity = -1.0f;
    int shownLength = -1;
};
} // namespace ofx::synth
