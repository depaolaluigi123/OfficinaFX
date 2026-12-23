#include "BreathReducerEditor.h"

#include "BreathReducerIds.h"

namespace ofx::breathreducer
{
using namespace gui::theme;

BreathReducerEditor::BreathReducerEditor (BreathReducerProcessor& p)
    : OfxEditorBase (p, 600, 344),
      proc (p),
      header (p.getState(), p.getPresets(), "Breath Reducer", copper),
      pDetect ("panel.detect", copper), pReduce ("panel.reduce", copper), pRoom ("panel.room", sage),
      pMonitor ("panel.monitor", sage), pMeter ("panel.level", sage),
      kEnergy (p.getState(), ids::energyThreshold, "k.energy", copper),
      kBreath (p.getState(), ids::breathThreshold, "k.breath", copper),
      kReduction (p.getState(), ids::reduction, "k.reduction", copper),
      kFadeIn (p.getState(), ids::fadeIn, "k.fadeIn", copper),
      kFadeOut (p.getState(), ids::fadeOut, "k.fadeOut", copper),
      kRoom (p.getState(), ids::roomTone, "k.room", sage),
      monitor (p.getState(), ids::monitor, "c.monitor"),
      meter (gui::OfxMeter::Kind::Level, 2, "m.out")
{
    content.addAndMakeVisible (header);
    header.setBounds (0, 0, 600, 40);
    auto place = [this] (juce::Component& c, int x, int y, int w, int h) {
        content.addAndMakeVisible (c);
        c.setBounds (x, y, w, h);
    };
    place (pDetect, 8, 48, 176, 150);
    place (kEnergy, 14, 76, 82, 94);
    place (kBreath, 98, 76, 82, 94);
    place (pReduce, 192, 48, 336, 150);
    place (kReduction, 204, 76, 100, 94);
    place (kFadeIn, 306, 76, 100, 94);
    place (kFadeOut, 408, 76, 100, 94);
    place (pRoom, 8, 206, 176, 130);
    place (kRoom, 14, 234, 82, 94);
    place (pMonitor, 192, 206, 336, 130);
    place (monitor, 204, 246, 160, 40);
    place (pMeter, 536, 48, 56, 288);
    place (meter, 540, 76, 48, 254);
    finishSetup();
    startTimerHz (30);
}

BreathReducerEditor::~BreathReducerEditor()
{
    stopTimer();
}

void BreathReducerEditor::timerCallback()
{
    auto& m = proc.getMeters();
    meter.setValue (0, juce::jmax (-100.0f, m.take (kMeterOutL)));
    meter.setValue (1, juce::jmax (-100.0f, m.take (kMeterOutR)));
}
} // namespace ofx::breathreducer
