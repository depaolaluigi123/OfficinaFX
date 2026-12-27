#include "SlicerEditor.h"

#include <ofx/gui/Theme.h>

namespace ofx::slicer
{
using namespace gui::theme;

namespace
{
    const juce::Colour kAccent { 0xffe27d6a };
    const char* kLaneKeys[4] = { "l.level", "l.chance", "l.pan", "l.filter" };

    void setParameter (SlicerProcessor& proc, const juce::String& id, float value)
    {
        auto* p = proc.getState().getParameter (id);
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (value));
        p->endChangeGesture();
    }
}

bool CellRow::isOn (const Params& p, int step) const noexcept
{
    return juce::String (lane) == ids::tie ? p.step[step].tie : p.step[step].accent;
}

void CellRow::paint (juce::Graphics& g)
{
    const auto params = proc.readParams();
    const auto b = getLocalBounds().toFloat().reduced (2.0f, 1.0f);
    const float w = b.getWidth() / (float) params.length;
    for (int s = 0; s < params.length; ++s)
    {
        const auto cell = juce::Rectangle<float> (b.getX() + w * (float) s, b.getY(), w, b.getHeight()).reduced (1.5f, 0.0f);
        g.setColour (isOn (params, s) ? accent : juce::Colour (0xff101215));
        g.fillRoundedRectangle (cell, 2.0f);
        g.setColour (border);
        g.drawRoundedRectangle (cell, 2.0f, 1.0f);
    }
}

void CellRow::mouseDown (const juce::MouseEvent& e)
{
    auto params = proc.readParams();
    const auto b = getLocalBounds().toFloat().reduced (2.0f, 1.0f);
    const int s = gui::StepSequencerView::stepAtX (e.position.x - b.getX(), b.getWidth(), params.length);
    const bool was = isOn (params, s);
    if (juce::String (lane) == ids::tie) // a tie belongs to the pattern
        proc.makeCustom();
    setParameter (proc, ids::step (lane, s), was ? 0.0f : 1.0f);
    repaint();
}

SlicerEditor::SlicerEditor (SlicerProcessor& p)
    : OfxEditorBase (p, 860, 568),
      proc (p),
      header (p.getState(), p.getPresets(), "Slicer", kAccent),
      panelSteps ("p.steps", kAccent),
      panelClock ("p.clock", kAccent),
      panelGate ("p.gate", kAccent),
      panelLanes ("p.lanes", kAccent),
      panelOut ("p.output", kAccent),
      bars (kAccent),
      ties (p, ids::tie, kAccent),
      accents (p, ids::mark, juce::Colour (0xffe8c46a)),
      pattern (p.getState(), ids::pattern, "k.pattern"),
      sync (p.getState(), ids::sync, "k.sync"),
      retrigger (p.getState(), ids::retrigger, "k.retrigger"),
      panOn (p.getState(), ids::panOn, "k.panOn", kAccent),
      filterOn (p.getState(), ids::filterOn, "k.filterOn", kAccent),
      meterIn (gui::OfxMeter::Kind::Level, 2, "m.in"),
      meterOut (gui::OfxMeter::Kind::Level, 2, "m.out")
{
    auto place = [this] (juce::Component& c, int x, int y, int w, int h)
    {
        content.addAndMakeVisible (c);
        c.setBounds (x, y, w, h);
    };
    auto knob = [&] (const char* id, const char* key, int x, int y)
    {
        knobs.push_back (std::make_unique<gui::OfxKnob> (p.getState(), id, key, kAccent));
        place (*knobs.back(), x, y, 62, 88);
        if (juce::String (id) == ids::rate)
            syncedKnob = knobs.back().get();
    };
    place (header, 0, 0, 860, 40);
    place (panelSteps, 8, 48, 844, 302);
    for (int k = 0; k < 4; ++k)
    {
        laneButtons[k].onClick = [this, k] { showLane (k); };
        laneButtons[k].setClickingTogglesState (false);
        place (laneButtons[k], 20 + k * 112, 70, 108, 22);
    }
    place (pattern, 660, 56, 180, 42);
    place (bars, 62, 102, 778, 194);
    place (ties, 62, 302, 778, 18);
    place (accents, 62, 324, 778, 18);
    tieLabel.setBounds (14, 302, 46, 18);
    accentLabel.setBounds (14, 324, 46, 18);
    content.addAndMakeVisible (tieLabel);
    content.addAndMakeVisible (accentLabel);
    for (auto* label : { &tieLabel, &accentLabel })
    {
        label->setFont (juce::Font (10.0f, juce::Font::bold));
        label->setColour (juce::Label::textColourId, textDim);
    }
    bars.onStepChanged = [this] (int s, float value)
    {
        if (lane == kLevelLane)
            proc.makeCustom();
        setParameter (proc, ids::step (laneId(), s), lane == kPanLane ? value * 200.0f - 100.0f : value * 100.0f);
    };

    place (panelClock, 8, 358, 274, 202);
    knob (ids::length, "k.steps", 18, 378);
    knob (ids::rate, "k.rate", 110, 378);
    knob (ids::swing, "k.swing", 202, 378);
    place (sync, 20, 490, 122, 46);
    place (retrigger, 150, 490, 122, 46);
    place (panelGate, 290, 358, 232, 202);
    knob (ids::gate, "k.gate", 298, 378);
    knob (ids::attack, "k.attack", 374, 378);
    knob (ids::release, "k.release", 450, 378);
    knob (ids::depth, "k.depth", 336, 470);
    knob (ids::accent, "k.accent", 412, 470);
    place (panelLanes, 530, 358, 130, 202);
    place (panOn, 538, 382, 114, 24);
    place (filterOn, 538, 412, 114, 24);
    knob (ids::resonance, "k.resonance", 564, 448);
    place (panelOut, 668, 358, 184, 202);
    knob (ids::mix, "k.mix", 678, 378);
    knob (ids::output, "k.output", 678, 470);
    place (meterIn, 752, 390, 40, 150);
    place (meterOut, 800, 390, 40, 150);
    finishSetup();
    showLane (kLevelLane);
    timerCallback();
    startTimerHz (30);
}

const char* SlicerEditor::laneId() const noexcept
{
    static const char* lanes[4] = { ids::level, ids::chance, ids::pan, ids::filter };
    return lanes[lane];
}

void SlicerEditor::showLane (int newLane)
{
    lane = newLane;
    bars.setBipolar (lane == kPanLane);
    for (int k = 0; k < 4; ++k)
        laneButtons[k].setColour (juce::TextButton::buttonColourId, k == lane ? kAccent.darker (0.5f) : panelRaised);
    timerCallback();
}

void SlicerEditor::timerCallback()
{
    const bool synced = proc.getState().getRawParameterValue (ids::sync)->load() > 0.5f;
    syncedKnob->setEnabled (! synced);
    syncedKnob->setAlpha (synced ? 0.35f : 1.0f);
    auto& m = proc.getMeters();
    auto level = [&m] (int slot) { const float v = m.take (slot); return v < -150.0f ? -100.0f : v; };
    meterIn.setValue (0, level (kMeterInL));
    meterIn.setValue (1, level (kMeterInR));
    meterOut.setValue (0, level (kMeterOutL));
    meterOut.setValue (1, level (kMeterOutR));

    for (int k = 0; k < 4; ++k)
        laneButtons[k].setButtonText (ofx::tr (kLaneKeys[k]));
    tieLabel.setText (ofx::tr ("l.tie"), juce::dontSendNotification);
    accentLabel.setText (ofx::tr ("l.accent"), juce::dontSendNotification);
    const auto params = proc.readParams();
    if (bars.getNumSteps() != params.length)
        bars.setNumSteps (params.length);
    for (int s = 0; s < params.length; ++s)
    {
        const auto& d = params.step[s];
        const float value = lane == kLevelLane ? d.level : lane == kChanceLane ? d.chance : lane == kPanLane ? 0.5f + 0.5f * d.pan : d.filter;
        if (std::abs (bars.getStepValue (s) - value) > 1.0e-4f)
            bars.setStepValue (s, value);
    }
    bars.setCurrentStep (proc.getCurrentStep());
    ties.repaint();
    accents.repaint();
}
} // namespace ofx::slicer
