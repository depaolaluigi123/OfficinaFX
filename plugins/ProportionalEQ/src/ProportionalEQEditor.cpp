#include "ProportionalEQEditor.h"

namespace ofx::proportionaleq
{
using namespace gui::theme;

namespace
{
    const juce::Colour accent { 0xff4fb3bf }; // teal

    std::vector<juce::String> shortLabels (const std::vector<float>& hz)
    {
        std::vector<juce::String> out;
        for (float f : hz)
            out.push_back (f >= 1000.0f ? juce::String (f / 1000.0f, std::abs (f / 1000.0f - std::round (f / 1000.0f)) < 0.01f ? 0 : 1) + "k"
                                        : juce::String ((int) f));
        return out;
    }
} // namespace

ProportionalEQEditor::ProportionalEQEditor (ProportionalEQProcessor& p)
    : OfxEditorBase (p, 760, 480),
      proc (p),
      header (p.getState(), p.getPresets(), "Proportional EQ", accent),
      panels { gui::OfxPanel ("panel.bands3", accent), gui::OfxPanel ("panel.bands4", accent), gui::OfxPanel ("panel.graphic", accent) },
      outputPanel ("panel.output", accent),
      layoutPanel ("panel.layout", accent),
      layoutSelect (p.getState(), ids::layout, accent, true)
{
    content.addAndMakeVisible (header);
    header.setBounds (0, 0, 760, 40);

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
    curve.setBounds (10, 48, 590, 150);

    layoutPanel.setBounds (610, 48, 140, 150);
    content.addAndMakeVisible (layoutPanel);
    content.addAndMakeVisible (layoutSelect);
    layoutSelect.setBounds (620, 74, 120, 66);
    steppedSwitch = std::make_unique<uikit::LampSwitch> (p.getState(), ids::stepped, "s.stepped", accent);
    limitSwitch = std::make_unique<uikit::LampSwitch> (p.getState(), ids::bandLimit, "s.bandLimit", accent);
    content.addAndMakeVisible (*steppedSwitch);
    content.addAndMakeVisible (*limitSwitch);
    steppedSwitch->setBounds (620, 146, 120, 20);
    limitSwitch->setBounds (620, 170, 120, 20);

    for (int g = 0; g < 3; ++g)
    {
        panels[(size_t) g].setBounds (10, 206, 590, 264);
        content.addChildComponent (panels[(size_t) g]);
    }
    outputPanel.setBounds (610, 206, 140, 264);
    content.addAndMakeVisible (outputPanel);

    // ---- 3-band
    {
        const std::array<const char*, 3> fid { ids::lf3Freq, ids::mf3Freq, ids::hf3Freq }, gid { ids::lf3Gain, ids::mf3Gain, ids::hf3Gain };
        const std::array<const char*, 3> key { "k.low", "k.mid", "k.high" };
        for (int b = 0; b < 3; ++b)
        {
            const int x = 10 + b * 196;
            addDial (fid[(size_t) b], "k.freq", { x + 43, 230, 110, 112 }, 0, (int) stepList (0, b).size(), &stepList (0, b));
            addDial (gid[(size_t) b], key[(size_t) b], { x + 43, 346, 110, 100 }, 0, 0, nullptr, true);
            if (b != 1)
                addSwitch (b == 0 ? ids::lf3Peak : ids::hf3Peak, "s.peak", { x + 48, 446, 100, 20 }, 0);
        }
    }
    // ---- 4-band
    {
        const std::array<const char*, 4> fid { ids::lf4Freq, ids::lmf4Freq, ids::hmf4Freq, ids::hf4Freq },
            gid { ids::lf4Gain, ids::lmf4Gain, ids::hmf4Gain, ids::hf4Gain };
        const std::array<const char*, 4> key { "k.low", "k.lowMid", "k.highMid", "k.high" };
        for (int b = 0; b < 4; ++b)
        {
            const int x = 10 + b * 147;
            addDial (fid[(size_t) b], "k.freq", { x + 16, 230, 115, 112 }, 1, (int) stepList (1, b).size(), &stepList (1, b));
            addDial (gid[(size_t) b], key[(size_t) b], { x + 16, 346, 115, 100 }, 1, 0, nullptr, true);
            if (b == 0 || b == 3)
                addSwitch (b == 0 ? ids::lf4Peak : ids::hf4Peak, "s.peak", { x + 24, 446, 100, 20 }, 1);
        }
    }
    // ---- graphic
    for (int i = 0; i < 10; ++i)
    {
        const juce::String key = "k.gr" + juce::String (i + 1);
        addDial (ids::gr[i], key.toRawUTF8(), { 16 + i * 58, 290, 56, 130 }, 2, 0, nullptr, true);
    }

    analogDial = std::make_unique<uikit::DialKnob> (p.getState(), ids::analog, "k.analog", accent);
    outDial = std::make_unique<uikit::DialKnob> (p.getState(), ids::outGain, "k.outGain", accent);
    analogDial->look.knurl = outDial->look.knurl = true;
    content.addAndMakeVisible (*analogDial);
    content.addAndMakeVisible (*outDial);
    analogDial->setBounds (625, 230, 110, 95);
    outDial->setBounds (625, 326, 110, 95);
    inSwitch = std::make_unique<uikit::LampSwitch> (p.getState(), ids::inOn, "s.inOn", accent);
    polaritySwitch = std::make_unique<uikit::LampSwitch> (p.getState(), ids::polarity, "s.polarity", accent);
    content.addAndMakeVisible (*inSwitch);
    content.addAndMakeVisible (*polaritySwitch);
    inSwitch->setBounds (620, 424, 120, 20);
    polaritySwitch->setBounds (620, 446, 120, 20);

    finishSetup();
    refreshCurve();
    showLayout (juce::jlimit (0, 2, (int) std::lround (p.getState().getRawParameterValue (ids::layout)->load())));
    startTimerHz (20);
}

ProportionalEQEditor::~ProportionalEQEditor()
{
    stopTimer();
}

uikit::DialKnob& ProportionalEQEditor::addDial (const char* id, const char* key, juce::Rectangle<int> bounds, int group,
                                               int steps, const std::vector<float>* list, bool bipolar)
{
    auto d = std::make_unique<uikit::DialKnob> (proc.getState(), id, key, accent, steps);
    d->look.knurl = steps > 0;
    d->look.bipolar = bipolar;
    if (list != nullptr)
        d->scale = shortLabels (*list);
    if (bipolar)
        d->snap = [this] (float v)
        {
            Settings s;
            proc.readSettings (s);
            return s.stepped ? 2.0f * std::round (v / 2.0f) : v;
        };
    auto& ref = *d;
    content.addChildComponent (ref);
    ref.setBounds (bounds);
    groups[(size_t) group].push_back (&ref);
    owned.push_back (std::move (d));
    return ref;
}

uikit::LampSwitch& ProportionalEQEditor::addSwitch (const char* id, const char* key, juce::Rectangle<int> bounds, int group)
{
    auto s = std::make_unique<uikit::LampSwitch> (proc.getState(), id, key, accent);
    auto& ref = *s;
    content.addChildComponent (ref);
    ref.setBounds (bounds);
    groups[(size_t) group].push_back (&ref);
    owned.push_back (std::move (s));
    return ref;
}

void ProportionalEQEditor::showLayout (int layout)
{
    if (layout == shownLayout)
        return;
    shownLayout = layout;
    for (int g = 0; g < 3; ++g)
    {
        panels[(size_t) g].setVisible (g == layout);
        for (auto* c : groups[(size_t) g])
            c->setVisible (g == layout);
    }
    limitSwitch->setEnabled (layout != kGraphic);
    limitSwitch->setAlpha (layout != kGraphic ? 1.0f : 0.35f);
}

void ProportionalEQEditor::refreshCurve()
{
    Settings s;
    proc.readSettings (s);
    eqkit::Spec sp[kStages];
    makeSpecs (s, sp);
    double hash = s.layout * 1000.0 + (s.stepped ? 1.0 : 0.0);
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

void ProportionalEQEditor::timerCallback()
{
    showLayout (juce::jlimit (0, 2, (int) std::lround (proc.getState().getRawParameterValue (ids::layout)->load())));
    refreshCurve();
}
} // namespace ofx::proportionaleq
