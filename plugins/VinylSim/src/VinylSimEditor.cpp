#include "VinylSimEditor.h"

#include "VinylSimIds.h"

namespace ofx::vinylsim
{
using namespace gui::theme;

VinylSimEditor::VinylSimEditor (VinylSimProcessor& p)
    : OfxEditorBase (p, 860, 450),
      proc (p),
      header (p.getState(), p.getPresets(), "Vinyl Sim", copper),
      deckPanel ("panel.deck", copper),
      surfacePanel ("panel.surface", copper),
      chainPanel ("panel.chain", copper),
      stopToggle (p.getState(), ids::stopEffect, "k.stopEffect", copper),
      meter (gui::OfxMeter::Kind::Level, 2, "m.out")
{
    content.addAndMakeVisible (header);
    header.setBounds (0, 0, 860, 40);

    int x = 14;
    auto addChoice = [&] (const char* id, const char* key, int w) {
        choices.push_back (std::make_unique<gui::OfxChoice> (p.getState(), id, key));
        content.addAndMakeVisible (*choices.back());
        choices.back()->setBounds (x, 46, w, 40);
        x += w + 10;
    };
    addChoice (ids::turntable, "c.turntable", 110);
    addChoice (ids::cartridge, "c.cartridge", 110);
    addChoice (ids::riaaStage, "c.riaaStage", 110);
    addChoice (ids::humFreq, "c.humFreq", 90);
    addChoice (ids::monitor, "c.monitor", 130);
    content.addAndMakeVisible (stopToggle);
    stopToggle.setBounds (x, 52, 80, 30);

    auto addRow = [&] (gui::OfxPanel& pnl, int y, int step, int w, std::initializer_list<const char*> idList) {
        pnl.setBounds (8, y, 844, 112);
        content.addAndMakeVisible (pnl);
        int kx = 16;
        for (auto* id : idList)
        {
            knobs.push_back (std::make_unique<gui::OfxKnob> (p.getState(), id, juce::String ("k.") + id, copper));
            content.addAndMakeVisible (*knobs.back());
            knobs.back()->setBounds (kx, y + 21, w, 90);
            kx += step;
        }
    };
    addRow (deckPanel, 92, 92, 78, { ids::generation, ids::armPosition, ids::wowRate, ids::wowDepth, ids::flutterRate,
                             ids::flutterDepth, ids::phaseDistortion, ids::pdLowCut, ids::pdHighCut });
    addRow (surfacePanel, 208, 104, 96, { ids::noise, ids::crackle, ids::clicks, ids::clicksDensity, ids::scratches,
                                 ids::scratchRate, ids::hum, ids::duckNoise });
    addRow (chainPanel, 324, 122, 78, { ids::ampQuality, ids::needleQuality, ids::cableQuality, ids::drive, ids::mix, ids::outGain });
    content.addAndMakeVisible (meter);
    meter.setBounds (770, 342, 70, 90);

    finishSetup();
    startTimerHz (30);
}

VinylSimEditor::~VinylSimEditor() { stopTimer(); }

void VinylSimEditor::timerCallback()
{
    auto& m = proc.getMeters();
    meter.setValue (0, juce::jmax (-100.0f, m.take (kMeterOutL)));
    meter.setValue (1, juce::jmax (-100.0f, m.take (kMeterOutR)));
}
} // namespace ofx::vinylsim
