#include "ExciterEditor.h"

#include "ExciterIds.h"

namespace ofx::exciter
{
using namespace gui::theme;

ExciterEditor::ExciterEditor (ExciterProcessor& p)
    : OfxEditorBase (p, 900, 396),
      proc (p),
      header (p.getState(), p.getPresets(), "Exciter", copper),
      pClassic ("panel.classic", copper), pGlobal ("panel.global", copper), pMulti ("panel.multi", sage),
      kTune (p.getState(), ids::tune, "k.tune", copper),
      kHarm (p.getState(), ids::harmonics, "k.harmonics", copper),
      kDrive (p.getState(), ids::drive, "k.drive", copper),
      kMix (p.getState(), ids::mix, "k.mix", copper),
      kNoise (p.getState(), ids::noise, "k.noise", copper),
      kPunch (p.getState(), ids::punch, "k.punch", sage),
      kDirect (p.getState(), ids::direct, "k.direct", sage),
      kOut (p.getState(), ids::outGain, "k.outGain", copper),
      cType (p.getState(), ids::type, "c.type"),
      cMode (p.getState(), ids::mode, "c.mode"),
      mIn (gui::OfxMeter::Kind::Level, 2, "m.in"),
      mOut (gui::OfxMeter::Kind::Level, 2, "m.out")
{
    content.addAndMakeVisible (header);
    header.setBounds (0, 0, 900, 40);
    auto place = [this] (juce::Component& c, int x, int y, int w, int h) {
        content.addAndMakeVisible (c);
        c.setBounds (x, y, w, h);
    };
    place (pClassic, 8, 48, 560, 168);
    place (pGlobal, 572, 48, 320, 168);
    place (pMulti, 8, 220, 884, 168);
    int x = 16;
    for (auto* k : { &kTune, &kHarm, &kDrive, &kMix, &kNoise })
    {
        place (*k, x, 88, 78, 124);
        x += 82;
    }
    place (cType, 432, 88, 124, 40);
    place (cMode, 432, 136, 124, 40);
    place (kPunch, 580, 88, 76, 124);
    place (kDirect, 660, 88, 76, 124);
    place (kOut, 740, 88, 76, 124);
    place (mIn, 828, 88, 28, 124);
    place (mOut, 860, 88, 28, 124);
    for (int b = 0; b < 5; ++b)
    {
        const juce::String n (b + 1);
        bandKnobs.push_back (std::make_unique<gui::OfxKnob> (p.getState(), ids::bandDrive[b], "k.bandDrive" + n, sage));
        place (*bandKnobs.back(), 16 + 172 * b, 260, 78, 124);
        bandKnobs.push_back (std::make_unique<gui::OfxKnob> (p.getState(), ids::bandWidth[b], "k.bandWidth" + n, copper));
        place (*bandKnobs.back(), 16 + 172 * b + 82, 260, 78, 124);
    }
    finishSetup();
    startTimerHz (30);
}

ExciterEditor::~ExciterEditor() { stopTimer(); }

void ExciterEditor::timerCallback()
{
    auto& m = proc.getMeters();
    mIn.setValue (0, juce::jmax (-100.0f, m.take (kMeterInL)));
    mIn.setValue (1, juce::jmax (-100.0f, m.take (kMeterInR)));
    mOut.setValue (0, juce::jmax (-100.0f, m.take (kMeterOutL)));
    mOut.setValue (1, juce::jmax (-100.0f, m.take (kMeterOutR)));
}
} // namespace ofx::exciter
