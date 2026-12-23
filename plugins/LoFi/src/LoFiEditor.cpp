#include "LoFiEditor.h"

#include "LoFiIds.h"

namespace ofx::lofi
{
using namespace gui::theme;

LoFiEditor::LoFiEditor (LoFiProcessor& p)
    : OfxEditorBase (p, 780, 300),
      header (p.getState(), p.getPresets(), "Lo-Fi", copper),
      crushPanel ("panel.crush", copper),
      tonePanel ("panel.tone", copper),
      aliasChoice (p.getState(), ids::aliasing, "c.aliasing"),
      linkToggle (p.getState(), ids::linkResampler, "k.linkResampler", copper)
{
    content.addAndMakeVisible (header);
    header.setBounds (0, 0, 780, 40);

    auto addRow = [&] (gui::OfxPanel& pnl, int y, std::initializer_list<const char*> idList) {
        pnl.setBounds (8, y, 764, 112);
        content.addAndMakeVisible (pnl);
        int kx = 16;
        for (auto* id : idList)
        {
            knobs.push_back (std::make_unique<gui::OfxKnob> (p.getState(), id, juce::String ("k.") + id, copper));
            content.addAndMakeVisible (*knobs.back());
            knobs.back()->setBounds (kx, y + 21, 84, 90);
            kx += 90;
        }
    };
    addRow (crushPanel, 48, { ids::bitDepth, ids::sampleRate, ids::jitter, ids::saturation, ids::power });
    addRow (tonePanel, 166, { ids::lpPre, ids::lpPost, ids::mix, ids::inGain, ids::outGain });
    content.addAndMakeVisible (aliasChoice);
    aliasChoice.setBounds (656, 84, 112, 40);
    content.addAndMakeVisible (linkToggle);
    linkToggle.setBounds (666, 214, 100, 30);

    finishSetup();
}
} // namespace ofx::lofi
