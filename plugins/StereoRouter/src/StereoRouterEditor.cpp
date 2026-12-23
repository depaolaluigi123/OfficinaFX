#include "StereoRouterEditor.h"

#include "StereoRouterIds.h"

namespace ofx::stereoRouter
{
using namespace gui::theme;

StereoRouterEditor::StereoRouterEditor (StereoRouterProcessor& p)
    : OfxEditorBase (p, 640, 330),
      proc (p),
      header (p.getState(), p.getPresets(), "Stereo Router", copper),
      pLeft ("sr.p.left", copper),
      pRight ("sr.p.right", copper),
      pOut ("sr.p.out", sage),
      pMeters ("sr.p.meters", copper),
      leftToLeft (p.getState(), ids::leftToLeft, "sr.s.toLeft", copper),
      leftToRight (p.getState(), ids::leftToRight, "sr.s.toRight", copper),
      rightToLeft (p.getState(), ids::rightToLeft, "sr.s.toLeft", copper),
      rightToRight (p.getState(), ids::rightToRight, "sr.s.toRight", copper),
      outGain (p.getState(), ids::outGain, "sr.s.gain", sage),
      invertLeft (p.getState(), ids::invertLeft, "sr.t.invL", sage),
      invertRight (p.getState(), ids::invertRight, "sr.t.invR", sage),
      mIn (gui::OfxMeter::Kind::Level, 2, "m.in"),
      mOut (gui::OfxMeter::Kind::Level, 2, "m.out")
{
    content.addAndMakeVisible (header);
    header.setBounds (0, 0, 640, 40);
    auto place = [this] (juce::Component& c, int x, int y, int w, int h) {
        content.addAndMakeVisible (c);
        c.setBounds (x, y, w, h);
    };
    place (pLeft, 8, 48, 510, 96);
    place (pRight, 8, 152, 510, 96);
    place (pOut, 8, 256, 510, 66);
    place (pMeters, 526, 48, 106, 274);

    place (leftToLeft, 18, 76, 490, 26);
    place (leftToRight, 18, 108, 490, 26);
    place (rightToLeft, 18, 180, 490, 26);
    place (rightToRight, 18, 212, 490, 26);
    place (outGain, 18, 284, 310, 26);
    place (invertLeft, 338, 287, 84, 20); // polarity of each output channel
    place (invertRight, 424, 287, 84, 20);

    place (mIn, 536, 84, 40, 228);
    place (mOut, 582, 84, 40, 228);
    finishSetup();
    startTimerHz (30);
}

StereoRouterEditor::~StereoRouterEditor()
{
    stopTimer();
}

void StereoRouterEditor::timerCallback()
{
    auto& m = proc.getMeters();
    mIn.setValue (0, juce::jmax (-100.0f, m.take (kMeterInL)));
    mIn.setValue (1, juce::jmax (-100.0f, m.take (kMeterInR)));
    mOut.setValue (0, juce::jmax (-100.0f, m.take (kMeterOutL)));
    mOut.setValue (1, juce::jmax (-100.0f, m.take (kMeterOutR)));
}
} // namespace ofx::stereoRouter
