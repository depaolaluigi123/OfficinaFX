#include "PseudoStereoEditor.h"

#include "PseudoStereoIds.h"

namespace ofx::pseudostereo
{
using namespace gui::theme;

PseudoStereoEditor::PseudoStereoEditor (PseudoStereoProcessor& p)
    : OfxEditorBase (p, 720, 358),
      proc (p),
      header (p.getState(), p.getPresets(), "Pseudo Stereo", copper),
      synthPanel ("p.synth", copper),
      outPanel ("p.output", copper),
      monPanel ("p.monitor", copper),
      spread (p.getState(), ids::spread, "k.spread", copper),
      density (p.getState(), ids::density, "k.density", copper),
      centerFreq (p.getState(), ids::centerFreq, "k.centerFreq", copper),
      sweeps (p.getState(), ids::sweeps, "k.sweeps", copper),
      lfSpread (p.getState(), ids::lfSpread, "k.lfSpread", copper),
      shape (p.getState(), ids::shape, "k.shape", copper),
      tweak (p.getState(), ids::tweak, "k.tweak", copper),
      delay (p.getState(), ids::delay, "k.delay", copper),
      xFeed (p.getState(), ids::xFeed, "k.xFeed", copper),
      width (p.getState(), ids::width, "k.width", copper),
      rotation (p.getState(), ids::rotation, "k.rotation", copper),
      inGain (p.getState(), ids::inGain, "k.inGain", copper),
      mode (p.getState(), ids::mode, "c.mode"),
      swapLR (p.getState(), ids::swapLR, "t.swapLR", copper),
      invL (p.getState(), ids::invL, "t.invL", copper),
      invR (p.getState(), ids::invR, "t.invR", copper)
{
    content.addAndMakeVisible (header);
    header.setBounds (0, 0, 720, 40);
    for (auto* c : std::initializer_list<juce::Component*> { &synthPanel, &outPanel, &monPanel })
        content.addAndMakeVisible (c);
    synthPanel.setBounds (8, 48, 704, 150);
    outPanel.setBounds (8, 206, 560, 144);
    monPanel.setBounds (576, 206, 136, 144);

    auto place = [this] (juce::Component& c, int x, int y, int w, int h) {
        content.addAndMakeVisible (c);
        c.setBounds (x, y, w, h);
    };
    gui::OfxKnob* k1[] = { &spread, &density, &centerFreq, &sweeps, &lfSpread, &shape, &tweak };
    for (int i = 0; i < 7; ++i)
        place (*k1[i], 18 + 84 * i, 78, 78, 108);
    place (mode, 610, 100, 94, 44);
    gui::OfxKnob* k2[] = { &delay, &xFeed, &width, &rotation, &inGain };
    for (int i = 0; i < 5; ++i)
        place (*k2[i], 18 + 84 * i, 236, 78, 108);
    place (swapLR, 448, 240, 110, 30);
    place (invL, 448, 276, 110, 30);
    place (invR, 448, 312, 110, 30);
    place (corr, 584, 280, 120, 28);

    finishSetup();
    startTimerHz (30);
}

PseudoStereoEditor::~PseudoStereoEditor()
{
    stopTimer();
}

void PseudoStereoEditor::timerCallback()
{
    corr.setValue (proc.getCorrelation());
}
} // namespace ofx::pseudostereo
