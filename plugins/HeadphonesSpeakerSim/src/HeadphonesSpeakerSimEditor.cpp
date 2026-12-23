#include "HeadphonesSpeakerSimEditor.h"

#include "HeadphonesSpeakerSimIds.h"

namespace ofx::headphonesspeakersim
{
namespace
{
    const juce::Colour kAccent { 0xff5fb0b7 };
}

HeadphonesSpeakerSimEditor::HeadphonesSpeakerSimEditor (HeadphonesSpeakerSimProcessor& p)
    : OfxEditorBase (p, 660, 400),
      proc (p),
      header (p.getState(), p.getPresets(), "Headphones Speaker Sim", kAccent),
      banner (kAccent),
      panelSpeakers ("p.speakers", kAccent),
      panelSpace ("p.space", kAccent),
      panelOut ("p.output", kAccent),
      view (p.getState(), kAccent),
      meterIn (gui::OfxMeter::Kind::Level, 2, "m.in"),
      meterOut (gui::OfxMeter::Kind::Level, 2, "m.out"),
      angleKnob (p.getState(), ids::angle, "k.angle", kAccent),
      distanceKnob (p.getState(), ids::distance, "k.distance", kAccent),
      roomKnob (p.getState(), ids::room, "k.room", kAccent),
      headKnob (p.getState(), ids::headSize, "k.headSize", kAccent),
      bassKnob (p.getState(), ids::bassTone, "k.bassTone", kAccent),
      amountKnob (p.getState(), ids::amount, "k.amount", kAccent),
      outKnob (p.getState(), ids::outGain, "k.outGain", kAccent),
      checkChoice (p.getState(), ids::check, "k.check")
{
    auto place = [this] (juce::Component& c, int x, int y, int w, int h)
    {
        content.addAndMakeVisible (c);
        c.setBounds (x, y, w, h);
    };
    place (header, 0, 0, 660, 40);
    place (banner, 8, 46, 644, 24);

    place (panelSpeakers, 8, 78, 324, 314);
    place (view, 16, 102, 308, 282);

    place (panelSpace, 340, 78, 312, 128);
    place (angleKnob, 350, 102, 70, 96);
    place (distanceKnob, 424, 102, 70, 96);
    place (roomKnob, 498, 102, 70, 96);
    place (headKnob, 572, 102, 70, 96);

    place (panelOut, 340, 214, 312, 178);
    place (meterIn, 346, 240, 32, 144);
    place (bassKnob, 384, 240, 72, 96);
    place (amountKnob, 460, 240, 72, 96);
    place (outKnob, 536, 240, 72, 96);
    place (meterOut, 614, 240, 32, 144);
    place (checkChoice, 384, 342, 224, 42);

    finishSetup();
    startTimerHz (30);
}

HeadphonesSpeakerSimEditor::~HeadphonesSpeakerSimEditor()
{
    stopTimer();
}

void HeadphonesSpeakerSimEditor::timerCallback()
{
    auto& m = proc.getMeters();
    meterIn.setValue (0, juce::jmax (-100.0f, m.take (kMeterInL)));
    meterIn.setValue (1, juce::jmax (-100.0f, m.take (kMeterInR)));
    meterOut.setValue (0, juce::jmax (-100.0f, m.take (kMeterOutL)));
    meterOut.setValue (1, juce::jmax (-100.0f, m.take (kMeterOutR)));
}
} // namespace ofx::headphonesspeakersim
