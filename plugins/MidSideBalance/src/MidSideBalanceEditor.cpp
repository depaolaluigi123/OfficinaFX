#include "MidSideBalanceEditor.h"

#include "MidSideBalanceIds.h"

namespace ofx::midsidebalance
{
using namespace gui::theme;

MidSideBalanceEditor::MidSideBalanceEditor (MidSideBalanceProcessor& p)
    : OfxEditorBase (p, 660, 270),
      proc (p),
      header (p.getState(), p.getPresets(), "Mid Side Balance", copper),
      levelPanel ("p.levels", copper),
      monPanel ("p.monitor", copper),
      center (p.getState(), ids::center, "k.center", copper),
      sides (p.getState(), ids::sides, "k.sides", copper),
      low (p.getState(), ids::low, "k.low", copper),
      high (p.getState(), ids::high, "k.high", copper),
      punch (p.getState(), ids::punch, "k.punch", copper),
      crossoverLow (p.getState(), ids::crossoverLow, "k.crossoverLow", copper),
      crossoverHigh (p.getState(), ids::crossoverHigh, "k.crossoverHigh", copper),
      masterGain (p.getState(), ids::masterGain, "k.masterGain", copper)
{
    content.addAndMakeVisible (header);
    header.setBounds (0, 0, 660, 40);
    content.addAndMakeVisible (levelPanel);
    content.addAndMakeVisible (monPanel);
    levelPanel.setBounds (8, 48, 644, 150);
    monPanel.setBounds (8, 206, 644, 56);
    gui::OfxKnob* k[] = { &center, &sides, &low, &high, &punch, &crossoverLow, &crossoverHigh, &masterGain };
    for (int i = 0; i < 8; ++i)
    {
        content.addAndMakeVisible (*k[i]);
        k[i]->setBounds (16 + 79 * i, 78, 75, 108);
    }
    content.addAndMakeVisible (corr);
    corr.setBounds (24, 228, 612, 28);

    finishSetup();
    startTimerHz (30);
}

MidSideBalanceEditor::~MidSideBalanceEditor()
{
    stopTimer();
}

void MidSideBalanceEditor::timerCallback()
{
    corr.setValue (proc.getCorrelation());
}
} // namespace ofx::midsidebalance
