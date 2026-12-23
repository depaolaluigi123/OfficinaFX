#include "ParallelHarmonicsEditor.h"

#include "ParallelHarmonicsIds.h"

namespace ofx::parallelharmonics
{
using namespace gui::theme;

ParallelHarmonicsEditor::ParallelHarmonicsEditor (ParallelHarmonicsProcessor& p)
    : OfxEditorBase (p, 880, 556),
      proc (p),
      header (p.getState(), p.getPresets(), "Parallel Harmonics", copper),
      pEdge ("panel.edge", copper), pBody ("panel.body", sage), pGlobal ("panel.global", copper),
      kDepth (p.getState(), ids::tapeDepth, "k.tapeDepth", copper),
      kMix (p.getState(), ids::mix, "k.mix", copper),
      kOut (p.getState(), ids::outGain, "k.outGain", copper),
      cMode (p.getState(), ids::harmonicsMode, "c.mode"),
      cTape (p.getState(), ids::tapeSpeed, "c.tapeSpeed"),
      tEqBypass (p.getState(), ids::eqBypass, "t.eqBypass", sage),
      mIn (gui::OfxMeter::Kind::Level, 2, "m.in"),
      mOut (gui::OfxMeter::Kind::Level, 2, "m.out")
{
    content.addAndMakeVisible (header);
    header.setBounds (0, 0, 880, 40);
    auto place = [this] (juce::Component& c, int x, int y, int w, int h) {
        content.addAndMakeVisible (c);
        c.setBounds (x, y, w, h);
    };
    place (pEdge, 8, 48, 860, 172);
    place (pBody, 8, 224, 860, 172);
    place (pGlobal, 8, 400, 860, 148);
    for (int g = 0; g < 2; ++g)
    {
        const int y0 = g == 0 ? 48 : 224;
        const auto accent = g == 0 ? copper : sage;
        for (int b = 0; b < 4; ++b)
        {
            const auto* id = g == 0 ? ids::edgeBand[b] : ids::bodyBand[b];
            const int x = 16 + 172 * b;
            choices.push_back (std::make_unique<gui::OfxChoice> (p.getState(), id[0], juce::String()));
            place (*choices.back(), x, y0 + 34, 164, 26);
            const char* keys[3] = { "k.freq", "k.gain", "k.q" };
            for (int k = 0; k < 3; ++k)
            {
                knobs.push_back (std::make_unique<gui::OfxKnob> (p.getState(), id[k + 1], keys[k], accent));
                place (*knobs.back(), x + 55 * k, y0 + 62, 54, 106);
            }
        }
        knobs.push_back (std::make_unique<gui::OfxKnob> (p.getState(), g == 0 ? ids::edgeSend : ids::bodySend, "k.send", accent));
        place (*knobs.back(), 712, y0 + 36, 66, 130);
        knobs.push_back (std::make_unique<gui::OfxKnob> (p.getState(), g == 0 ? ids::edgeReturn : ids::bodyReturn, "k.return", accent));
        place (*knobs.back(), 786, y0 + 36, 66, 130);
    }
    place (cMode, 16, 436, 150, 40);
    place (cTape, 16, 484, 150, 40);
    place (tEqBypass, 180, 440, 130, 26);
    place (kDepth, 340, 436, 76, 106);
    place (kMix, 440, 436, 76, 106);
    place (kOut, 540, 436, 76, 106);
    place (mIn, 700, 436, 30, 106);
    place (mOut, 736, 436, 30, 106);
    finishSetup();
    startTimerHz (30);
}

ParallelHarmonicsEditor::~ParallelHarmonicsEditor() { stopTimer(); }

void ParallelHarmonicsEditor::timerCallback()
{
    auto& m = proc.getMeters();
    mIn.setValue (0, juce::jmax (-100.0f, m.take (kMeterInL)));
    mIn.setValue (1, juce::jmax (-100.0f, m.take (kMeterInR)));
    mOut.setValue (0, juce::jmax (-100.0f, m.take (kMeterOutL)));
    mOut.setValue (1, juce::jmax (-100.0f, m.take (kMeterOutR)));
}
} // namespace ofx::parallelharmonics
