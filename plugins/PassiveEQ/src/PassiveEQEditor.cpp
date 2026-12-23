#include "PassiveEQEditor.h"

namespace ofx::passiveeq
{
using namespace gui::theme;

namespace
{
    const juce::Colour accent { 0xff9cb26b };   // olive
    const juce::Colour capColour { 0xff2d3328 };

    std::vector<juce::String> labels (const std::vector<float>& hz)
    {
        std::vector<juce::String> out;
        for (float f : hz)
            out.push_back (f >= 1000.0f ? juce::String (f / 1000.0f, std::abs (f / 1000.0f - std::round (f / 1000.0f)) < 0.01f ? 0 : 1) + "k"
                                        : juce::String ((int) f));
        return out;
    }
} // namespace

PassiveEQEditor::PassiveEQEditor (PassiveEQProcessor& p)
    : OfxEditorBase (p, 880, 480),
      proc (p),
      header (p.getState(), p.getPresets(), "Passive EQ", accent),
      programPanel ("panel.program", accent),
      midPanel ("panel.mid", accent),
      outputPanel ("panel.output", accent),
      sectionSelect (p.getState(), ids::section, accent)
{
    content.addAndMakeVisible (header);
    header.setBounds (0, 0, 880, 40);
    content.addAndMakeVisible (sectionSelect);
    sectionSelect.setBounds (10, 48, 330, 26);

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
    curve.setBounds (10, 80, 860, 112);

    programPanel.setBounds (10, 200, 500, 272);
    midPanel.setBounds (516, 200, 262, 272);
    outputPanel.setBounds (784, 200, 86, 272);
    content.addAndMakeVisible (programPanel);
    content.addAndMakeVisible (midPanel);
    content.addAndMakeVisible (outputPanel);

    const int y1 = 226, y2 = 344, h = 116;
    // program: low group, then high group
    dial (ids::lowFreq, "k.lowFreq", { 30, y1, 100, h }, true, false, &lowSteps());
    dial (ids::lowBoost, "k.lowBoost", { 170, y1, 100, h }, true, false, nullptr, true);
    dial (ids::lowAtten, "k.lowAtten", { 310, y1, 100, h }, true, false, nullptr, true);
    dial (ids::highFreq, "k.highFreq", { 14, y2, 92, h }, true, false, &highSteps());
    dial (ids::highBoost, "k.highBoost", { 110, y2, 92, h }, true, false, nullptr, true);
    dial (ids::bandwidth, "k.bandwidth", { 206, y2, 92, h }, true, false, nullptr, true);
    dial (ids::highAttenFreq, "k.highAttenFreq", { 302, y2, 92, h }, true, false, &highAttenSteps());
    dial (ids::highAtten, "k.highAtten", { 398, y2, 92, h }, true, false, nullptr, true);
    // mid
    dial (ids::lmFreq, "k.lmFreq", { 520, y1, 82, h }, false, true, &lmSteps());
    dial (ids::midFreq, "k.midFreq", { 606, y1, 82, h }, false, true, &midSteps());
    dial (ids::hmFreq, "k.hmFreq", { 692, y1, 82, h }, false, true, &hmSteps());
    dial (ids::lmPeak, "k.lmPeak", { 520, y2, 82, h }, false, true, nullptr, true);
    dial (ids::midDip, "k.midDip", { 606, y2, 82, h }, false, true, nullptr, true);
    dial (ids::hmPeak, "k.hmPeak", { 692, y2, 82, h }, false, true, nullptr, true);

    {
        auto d = std::make_unique<uikit::DialKnob> (p.getState(), ids::tubeDrive, "k.tubeDrive", accent);
        d->look.knurl = true;
        d->look.cap = capColour;
        d->scaleTicks = 6;
        content.addAndMakeVisible (*d);
        d->setBounds (788, y1, 78, h);
        owned.push_back (std::move (d));
        auto g = std::make_unique<uikit::DialKnob> (p.getState(), ids::gain, "k.gain", accent);
        g->look.knurl = true;
        g->look.cap = capColour;
        g->look.bipolar = true;
        content.addAndMakeVisible (*g);
        g->setBounds (788, y2, 78, h);
        owned.push_back (std::move (g));
        auto s = std::make_unique<uikit::LampSwitch> (p.getState(), ids::inOn, "s.inOn", accent);
        content.addAndMakeVisible (*s);
        s->setBounds (790, 446, 74, 20);
        owned.push_back (std::move (s));
    }

    finishSetup();
    refreshCurve();
    startTimerHz (20);
}

PassiveEQEditor::~PassiveEQEditor()
{
    stopTimer();
}

uikit::DialKnob& PassiveEQEditor::dial (const char* id, const char* key, juce::Rectangle<int> bounds, bool isProgram, bool isMid,
                                       const std::vector<float>* list, bool tenScale)
{
    auto d = std::make_unique<uikit::DialKnob> (proc.getState(), id, key, accent, list != nullptr ? (int) list->size() : 0);
    d->look.knurl = true;
    d->look.cap = capColour;
    if (list != nullptr)
        d->scale = labels (*list);
    else if (tenScale)
    {
        d->scaleTicks = 11;
        for (int i = 0; i <= 10; ++i)
            d->scale.push_back (juce::String (i));
    }
    auto* proc2 = &proc;
    d->isDisabled = [proc2, isProgram, isMid]
    {
        const int sec = (int) std::lround (proc2->getState().getRawParameterValue (ids::section)->load());
        return (isProgram && sec == kMid) || (isMid && sec == kProgram);
    };
    auto& ref = *d;
    content.addAndMakeVisible (ref);
    ref.setBounds (bounds);
    owned.push_back (std::move (d));
    return ref;
}

void PassiveEQEditor::refreshCurve()
{
    Settings s;
    proc.readSettings (s);
    eqkit::Spec sp[kStages];
    makeSpecs (s, sp);
    double hash = s.section;
    for (int i = 0; i < kStages; ++i)
    {
        bqOn[(size_t) i] = sp[i].kind != eqkit::Kind::Off && std::abs (sp[i].gainDb) > 1.0e-4;
        if (bqOn[(size_t) i])
            bq[(size_t) i] = eqkit::design (sp[i], proc.getCurrentSampleRate());
        hash += (i + 1) * (sp[i].freq * 0.001 + sp[i].gainDb + sp[i].q * 3.0 + (double) (int) sp[i].kind);
    }
    if (hash != lastHash)
    {
        lastHash = hash;
        curve.repaint();
    }
    if (s.section != lastSection)
    {
        lastSection = s.section;
        content.repaint();
    }
}

void PassiveEQEditor::timerCallback()
{
    refreshCurve();
}
} // namespace ofx::passiveeq
