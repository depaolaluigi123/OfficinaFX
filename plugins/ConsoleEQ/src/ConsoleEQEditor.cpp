#include "ConsoleEQEditor.h"

namespace ofx::consoleeq
{
using namespace gui::theme;

namespace
{
    const juce::Colour accent { 0xffc9a24d }; // brass
}

ConsoleEQEditor::ConsoleEQEditor (ConsoleEQProcessor& p)
    : OfxEditorBase (p, 800, 480),
      proc (p),
      header (p.getState(), p.getPresets(), "Console EQ", accent),
      panels { gui::OfxPanel ("panel.filters", accent), gui::OfxPanel ("panel.lf", accent), gui::OfxPanel ("panel.lmf", accent),
               gui::OfxPanel ("panel.hmf", accent), gui::OfxPanel ("panel.hf", accent), gui::OfxPanel ("panel.output", accent) },
      curvePanel ("panel.curve", accent),
      flavourSelect (p.getState(), ids::flavour, accent)
{
    content.addAndMakeVisible (header);
    header.setBounds (0, 0, 800, 40);

    curve.accent = accent;
    curve.rangeDb = 18.0;
    curve.response = [this] (double hz)
    {
        double db = 0.0;
        for (int i = 0; i < kStages; ++i)
            if (bqOn[(size_t) i])
                db += eqkit::magnitudeDb (bq[(size_t) i], proc.getCurrentSampleRate(), hz);
        return db;
    };
    content.addAndMakeVisible (curve);
    curve.setBounds (10, 48, 600, 142);

    curvePanel.setBounds (620, 48, 170, 142);
    content.addAndMakeVisible (curvePanel);
    content.addAndMakeVisible (flavourSelect);
    flavourSelect.setBounds (630, 74, 150, 26);
    lamp (ids::eqIn, "s.eqIn", { 630, 112, 150, 20 });
    lamp (ids::phaseRev, "s.phaseRev", { 630, 138, 150, 20 });

    // module x positions
    const int xFilters = 10, xBands = 116, bandW = 140, gap = 6, xOut = 700;
    const int top = 198, h = 274;
    panels[0].setBounds (xFilters, top, 100, h);
    for (int b = 0; b < 4; ++b)
        panels[(size_t) b + 1].setBounds (xBands + b * (bandW + gap), top, bandW, h);
    panels[5].setBounds (xOut, top, 90, h);
    for (auto& pn : panels)
        content.addAndMakeVisible (pn);

    dial (ids::hpf, "k.hpf", { 14, top + 26, 92, 104 }).scaleTicks = 0;
    dial (ids::lpf, "k.lpf", { 14, top + 138, 92, 104 });

    struct Col { const char* gain; const char* freq; const char* q; const char* sw; const char* swKey; };
    const Col cols[4] = { { ids::lfGain, ids::lfFreq, nullptr, ids::lfBell, "s.bell" },
                          { ids::lmfGain, ids::lmfFreq, ids::lmfQ, ids::lmfDiv3, "s.div3" },
                          { ids::hmfGain, ids::hmfFreq, ids::hmfQ, ids::hmfMul3, "s.mul3" },
                          { ids::hfGain, ids::hfFreq, nullptr, ids::hfBell, "s.bell" } };
    for (int b = 0; b < 4; ++b)
    {
        const int x = xBands + b * (bandW + gap);
        auto& g = dial (cols[b].gain, "k.gain", { x + 6, top + 24, bandW - 12, 108 }, true);
        g.scaleTicks = 13;
        g.look.knurl = true;
        if (cols[b].q != nullptr)
        {
            dial (cols[b].freq, "k.freq", { x + 4, top + 136, 74, 98 });
            dial (cols[b].q, "k.q", { x + 80, top + 136, 56, 98 });
        }
        else
            dial (cols[b].freq, "k.freq", { x + 20, top + 136, 100, 98 });
        lamp (cols[b].sw, cols[b].swKey, { x + 14, top + 242, bandW - 28, 22 });
    }
    {
        auto& o = dial (ids::outGain, "k.outGain", { 704, top + 26, 82, 108 }, true);
        o.look.knurl = true;
        dial (ids::analog, "k.analog", { 704, top + 140, 82, 108 }).look.knurl = true;
    }

    finishSetup();
    refreshCurve();
    startTimerHz (20);
}

ConsoleEQEditor::~ConsoleEQEditor()
{
    stopTimer();
}

uikit::DialKnob& ConsoleEQEditor::dial (const char* id, const char* key, juce::Rectangle<int> bounds, bool bipolar)
{
    auto d = std::make_unique<uikit::DialKnob> (proc.getState(), id, key, accent);
    d->look.bipolar = bipolar;
    d->look.arc = false;
    d->look.capScale = 0.78f;
    d->scaleTicks = 11;
    auto& ref = *d;
    content.addAndMakeVisible (ref);
    ref.setBounds (bounds);
    owned.push_back (std::move (d));
    return ref;
}

uikit::LampSwitch& ConsoleEQEditor::lamp (const char* id, const char* key, juce::Rectangle<int> bounds)
{
    auto s = std::make_unique<uikit::LampSwitch> (proc.getState(), id, key, accent);
    auto& ref = *s;
    content.addAndMakeVisible (ref);
    ref.setBounds (bounds);
    owned.push_back (std::move (s));
    return ref;
}

void ConsoleEQEditor::refreshCurve()
{
    Settings s;
    proc.readSettings (s);
    eqkit::Spec sp[kStages];
    makeSpecs (s, sp);
    double hash = s.flavour;
    for (int i = 0; i < kStages; ++i)
    {
        bqOn[(size_t) i] = sp[i].kind != eqkit::Kind::Off && (! sp[i].hasGain() || std::abs (sp[i].gainDb) > 1.0e-4);
        if (bqOn[(size_t) i])
            bq[(size_t) i] = eqkit::design (sp[i], proc.getCurrentSampleRate());
        hash += (i + 1) * (sp[i].freq * 0.001 + sp[i].gainDb + sp[i].q * 3.0 + (double) (int) sp[i].kind);
    }
    if (hash != lastHash)
    {
        lastHash = hash;
        curve.repaint();
    }
}

void ConsoleEQEditor::timerCallback()
{
    refreshCurve();
}
} // namespace ofx::consoleeq
