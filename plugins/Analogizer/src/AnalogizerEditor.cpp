#include "AnalogizerEditor.h"

#include "AnalogizerIds.h"

namespace ofx::analogizer
{
using namespace gui::theme;

namespace
{
    const juce::Colour kAccent { 0xffe0a64f };
}

IlluminatedSwitch::IlluminatedSwitch (juce::RangedAudioParameter& parameter, juce::Colour a)
    : juce::Button ("analogize"), accent (a), attachment (parameter, *this)
{
    setClickingTogglesState (true);
}

void IlluminatedSwitch::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    const auto area = getLocalBounds().toFloat().reduced (6.0f);
    const float d = juce::jmin (area.getWidth(), area.getHeight() - 22.0f);
    const auto disc = juce::Rectangle<float> (d, d).withCentre ({ area.getCentreX(), area.getY() + d * 0.5f });
    const bool on = getToggleState();

    if (on)
    {
        for (int i = 4; i >= 1; --i)
        {
            g.setColour (accent.withAlpha (0.05f * (float) (5 - i)));
            g.fillEllipse (disc.expanded ((float) i * 3.0f));
        }
    }
    g.setColour (panelRaised);
    g.fillEllipse (disc);
    g.setColour (on ? accent : border);
    g.drawEllipse (disc.reduced (1.0f), on ? 3.0f : 2.0f);

    const auto inner = disc.reduced (d * 0.18f);
    juce::ColourGradient grad (on ? accent.brighter (0.4f) : panel.brighter (0.1f), inner.getCentreX(), inner.getY(),
                               on ? accent.darker (0.3f) : panel.darker (0.4f), inner.getCentreX(), inner.getBottom(), false);
    g.setGradientFill (grad);
    g.fillEllipse (down ? inner.reduced (2.0f) : inner);
    if (highlighted)
    {
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.fillEllipse (inner);
    }

    g.setColour (on ? kAccent : textDim);
    g.setFont (juce::Font (13.0f, juce::Font::bold));
    g.drawText (tr ("t.switch"), getLocalBounds().removeFromBottom (20), juce::Justification::centred, false);
}

void ActivityLed::setActive (bool on)
{
    const float target = on ? 1.0f : 0.0f;
    const float next = target > level ? target : juce::jmax (target, level - 0.25f);
    if (next != level)
    {
        level = next;
        repaint();
    }
}

void ActivityLed::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    auto caption = area.removeFromBottom (14.0f);
    const float d = juce::jmin (area.getWidth(), area.getHeight()) - 4.0f;
    const auto led = juce::Rectangle<float> (d, d).withCentre (area.getCentre());
    if (level > 0.01f)
    {
        g.setColour (colour.withAlpha (0.25f * level));
        g.fillEllipse (led.expanded (5.0f));
    }
    g.setColour (juce::Colour (0xff2b2418).interpolatedWith (colour, level));
    g.fillEllipse (led);
    g.setColour (border);
    g.drawEllipse (led, 1.0f);
    g.setColour (textDim);
    g.setFont (juce::Font (10.0f, juce::Font::bold));
    g.drawText (tr (key), caption, juce::Justification::centred, false);
}

AnalogizerEditor::AnalogizerEditor (AnalogizerProcessor& p)
    : OfxEditorBase (p, 560, 300),
      proc (p),
      header (p.getState(), p.getPresets(), "Analogizer", kAccent),
      powerSwitch (*p.getState().getParameter (ids::active), kAccent),
      intensityKnob (p.getState(), ids::intensity, "k.intensity", kAccent),
      led1 ("led.ch1", kAccent),
      led2 ("led.ch2", kAccent),
      inMeter (gui::OfxMeter::Kind::Level, 2, "m.in"),
      outMeter (gui::OfxMeter::Kind::Level, 2, "m.out")
{
    content.addAndMakeVisible (header);
    header.setBounds (0, 0, 560, 40);
    content.addAndMakeVisible (inMeter);
    inMeter.setBounds (24, 56, 52, 228);
    content.addAndMakeVisible (outMeter);
    outMeter.setBounds (484, 56, 52, 228);
    content.addAndMakeVisible (led1);
    led1.setBounds (147, 54, 48, 32);
    content.addAndMakeVisible (led2);
    led2.setBounds (213, 54, 48, 32);
    content.addAndMakeVisible (powerSwitch);
    powerSwitch.setBounds (114, 96, 180, 180);
    content.addAndMakeVisible (intensityKnob);
    intensityKnob.setBounds (316, 92, 140, 170);

    finishSetup();
    startTimerHz (30);
}

AnalogizerEditor::~AnalogizerEditor()
{
    stopTimer();
}

void AnalogizerEditor::timerCallback()
{
    auto& m = proc.getMeters();
    inMeter.setValue (0, juce::jmax (-100.0f, m.take (kMeterInL)));
    inMeter.setValue (1, juce::jmax (-100.0f, m.take (kMeterInR)));
    outMeter.setValue (0, juce::jmax (-100.0f, m.take (kMeterOutL)));
    outMeter.setValue (1, juce::jmax (-100.0f, m.take (kMeterOutR)));
    led1.setActive (m.take (kMeterLedL) > kLedThresholdDb);
    led2.setActive (m.take (kMeterLedR) > kLedThresholdDb);
}
} // namespace ofx::analogizer
