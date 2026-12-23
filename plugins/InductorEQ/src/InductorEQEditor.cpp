#include "InductorEQEditor.h"

namespace ofx::inductoreq
{
using namespace gui::theme;

namespace
{
    const juce::Colour accent { 0xffc0694a }; // rust
    const juce::Colour capColour { 0xff34302c };

    std::vector<juce::String> labels (const std::vector<float>& hz)
    {
        std::vector<juce::String> out;
        for (float f : hz)
            out.push_back (f <= 0.0f ? juce::String ("off")
                                     : f >= 1000.0f ? juce::String (f / 1000.0f, std::abs (f / 1000.0f - std::round (f / 1000.0f)) < 0.01f ? 0 : 1) + "k"
                                                    : juce::String ((int) f));
        return out;
    }
} // namespace

void InductorEQEditor::Faceplate::paint (juce::Graphics& g)
{
    for (auto p : screws)
    {
        g.setColour (juce::Colour (0xff15171a));
        g.fillEllipse (juce::Rectangle<float> (9.0f, 9.0f).withCentre (p));
        g.setColour (juce::Colour (0xff4a4f58));
        g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre (p));
        g.setColour (juce::Colour (0xff22262c));
        g.drawLine (p.x - 2.5f, p.y - 1.0f, p.x + 2.5f, p.y + 1.0f, 1.2f);
    }
}

InductorEQEditor::InductorEQEditor (InductorEQProcessor& p)
    : OfxEditorBase (p, 820, 500),
      proc (p),
      header (p.getState(), p.getPresets(), "Inductor EQ", accent),
      panels { gui::OfxPanel ("panel.model3", accent), gui::OfxPanel ("panel.model4", accent), gui::OfxPanel ("panel.mastering", accent),
               gui::OfxPanel ("panel.tube", accent) },
      preampPanel ("panel.preamp", accent),
      curvePanel ("panel.curve", accent),
      modelSelect (p.getState(), ids::model, accent)
{
    content.addAndMakeVisible (header);
    header.setBounds (0, 0, 820, 40);
    content.addAndMakeVisible (modelSelect);
    modelSelect.setBounds (10, 48, 580, 28);

    curve.accent = accent;
    curve.rangeDb = 20.0;
    curve.response = [this] (double hz)
    {
        double db = 0.0;
        for (int i = 0; i < kStages; ++i)
            if (bqOn[0][(size_t) i])
                db += eqkit::magnitudeDb (bq[0][(size_t) i], proc.getCurrentSampleRate(), hz);
        return db;
    };
    curve.secondary = [this] (double hz)
    {
        if (! showSecond)
            return -1000.0;
        double db = 0.0;
        for (int i = 0; i < kStages; ++i)
            if (bqOn[1][(size_t) i])
                db += eqkit::magnitudeDb (bq[1][(size_t) i], proc.getCurrentSampleRate(), hz);
        return db;
    };
    content.addAndMakeVisible (curve);
    curve.setBounds (10, 84, 580, 118);

    for (int m = 0; m < 4; ++m)
    {
        panels[(size_t) m].setBounds (10, 210, 580, 282);
        content.addChildComponent (panels[(size_t) m]);
    }
    preampPanel.setBounds (600, 48, 210, 444);
    content.addAndMakeVisible (preampPanel);
    faceplate.setInterceptsMouseClicks (false, false);
    faceplate.setBounds (0, 0, 820, 500);
    faceplate.setScrews ({ { 612, 60 }, { 798, 60 }, { 612, 480 }, { 798, 480 } });
    content.addAndMakeVisible (faceplate);

    const int y0 = 210 + 24;   // first row of dials in the model panels
    const int rowH = 112;

    // ---- three-band: 4 columns of 140
    {
        dial (ids::hpf3, "k.hpf", { 24, y0, 112, rowH }, 0, &hpfSteps());
        dial (ids::lf3Freq, "k.freq", { 164, y0, 112, rowH }, 0, &lf3Steps());
        dial (ids::lf3Gain, "k.lf", { 164, y0 + rowH + 6, 112, rowH }, 0, nullptr, true);
        dial (ids::mf3Freq, "k.freq", { 304, y0, 112, rowH }, 0, &mf3Steps());
        dial (ids::mf3Gain, "k.mf", { 304, y0 + rowH + 6, 112, rowH }, 0, nullptr, true);
        addFixedLabel ("12 kHz", { 444, y0 + 30, 112, 40 }, 0);
        dial (ids::hf3Gain, "k.hf", { 444, y0 + rowH + 6, 112, rowH }, 0, nullptr, true);
    }
    // ---- four-band: 6 columns of 96
    {
        const int w = 92;
        auto cx = [] (int i) { return 14 + i * 96; };
        dial (ids::hpf4, "k.hpf", { cx (0), y0, w, rowH }, 1, &hpfSteps());
        dial (ids::lf4Freq, "k.freq", { cx (1), y0, w, rowH }, 1, &lf3Steps());
        dial (ids::lf4Gain, "k.lf", { cx (1), y0 + rowH + 6, w, rowH }, 1, nullptr, true);
        dial (ids::lmf4Freq, "k.freq", { cx (2), y0, w, rowH }, 1, &lmf4Steps());
        dial (ids::lmf4Gain, "k.lmf", { cx (2), y0 + rowH + 6, w, rowH }, 1, nullptr, true);
        lamp (ids::lmf4HiQ, "s.hiQ", { cx (2) + 2, y0 + 2 * rowH + 12, w - 4, 20 }, 1);
        dial (ids::hmf4Freq, "k.freq", { cx (3), y0, w, rowH }, 1, &hmf4Steps());
        dial (ids::hmf4Gain, "k.hmf", { cx (3), y0 + rowH + 6, w, rowH }, 1, nullptr, true);
        lamp (ids::hmf4HiQ, "s.hiQ", { cx (3) + 2, y0 + 2 * rowH + 12, w - 4, 20 }, 1);
        addFixedLabel ("12 kHz", { cx (4), y0 + 30, w, 40 }, 1);
        dial (ids::hf4Gain, "k.hf", { cx (4), y0 + rowH + 6, w, rowH }, 1, nullptr, true);
        dial (ids::lpf4, "k.lpf", { cx (5), y0, w, rowH }, 1, &lpfSteps());
    }
    // ---- mastering: 3 columns of 190 under the stereo selector
    {
        stereoSelect = std::make_unique<uikit::Segmented> (p.getState(), ids::stereoMode, accent);
        content.addChildComponent (*stereoSelect);
        stereoSelect->setBounds (20, 236, 250, 24);
        groups[2].push_back (stereoSelect.get());
        const char* f[3] = { ids::mbFreq, ids::mtFreq, ids::mxFreq };
        const char* g[3] = { ids::mbGain, ids::mtGain, ids::mxGain };
        const char* gb[3] = { ids::mbGainB, ids::mtGainB, ids::mxGainB };
        const char* wd[3] = { ids::mbWidth, ids::mtWidth, ids::mxWidth };
        const char* bl[3] = { ids::mbBell, ids::mtBell, ids::mxBell };
        const std::vector<float>* lists[3] = { &massBassSteps(), &massTrebleSteps(), &massTopSteps() };
        const char* names[3] = { "k.bass", "k.treble", "k.top" };
        for (int b = 0; b < 3; ++b)
        {
            const int x = 14 + b * 192;
            dial (f[b], names[b], { x + 44, 266, 100, 100 }, 2, lists[b]);
            dial (g[b], "k.gainA", { x + 4, 368, 88, 86 }, 2, nullptr, true);
            dial (gb[b], "k.gainB", { x + 98, 368, 88, 86 }, 2, nullptr, true);
            auto seg = std::make_unique<uikit::Segmented> (p.getState(), wd[b], accent);
            content.addChildComponent (*seg);
            seg->setBounds (x + 6, 460, 124, 22);
            groups[2].push_back (seg.get());
            owned.push_back (std::move (seg));
            lamp (bl[b], "s.bell", { x + 136, 460, 52, 22 }, 2);
        }
    }
    // ---- tube shelf
    {
        dial (ids::tlFreq, "k.lf", { 40, y0, 112, rowH }, 3, &tubeLowSteps());
        dial (ids::tlBoost, "k.boost", { 14, y0 + rowH + 6, 92, rowH }, 3);
        dial (ids::tlCut, "k.cut", { 106, y0 + rowH + 6, 92, rowH }, 3);
        dial (ids::tmFreq, "k.mf", { 245, y0, 112, rowH }, 3, &tubeMidSteps());
        dial (ids::tmGain, "k.gain", { 245, y0 + rowH + 6, 112, rowH }, 3, nullptr, true);
        dial (ids::thFreq, "k.hf", { 440, y0, 112, rowH }, 3, &tubeHighSteps());
        dial (ids::thGain, "k.gain", { 440, y0 + rowH + 6, 112, rowH }, 3, nullptr, true);
    }

    // ---- preamp and global controls
    {
        auto addGlobal = [this] (const char* id, const char* key, juce::Rectangle<int> b, bool bipolar)
        {
            auto d = std::make_unique<uikit::DialKnob> (proc.getState(), id, key, accent);
            d->look.knurl = true;
            d->look.cap = capColour;
            d->look.bipolar = bipolar;
            content.addAndMakeVisible (*d);
            d->setBounds (b);
            owned.push_back (std::move (d));
        };
        addGlobal (ids::preampDrive, "k.drive", { 612, 76, 186, 130 }, false);
        addGlobal (ids::inGain, "k.inGain", { 612, 214, 90, 104 }, true);
        addGlobal (ids::outGain, "k.outGain", { 708, 214, 90, 104 }, true);
        auto addLamp = [this] (const char* id, const char* key, juce::Rectangle<int> b)
        {
            auto l = std::make_unique<uikit::LampSwitch> (proc.getState(), id, key, accent);
            content.addAndMakeVisible (*l);
            l->setBounds (b);
            owned.push_back (std::move (l));
        };
        addLamp (ids::preampOn, "s.preampOn", { 616, 340, 178, 22 });
        addLamp (ids::phase, "s.phase", { 616, 368, 178, 22 });
        addLamp (ids::noise, "s.noise", { 616, 396, 178, 22 });
    }

    finishSetup();
    refreshCurve();
    showModel (juce::jlimit (0, 3, (int) std::lround (p.getState().getRawParameterValue (ids::model)->load())));
    startTimerHz (20);
}

InductorEQEditor::~InductorEQEditor()
{
    stopTimer();
}

uikit::DialKnob& InductorEQEditor::dial (const char* id, const char* key, juce::Rectangle<int> bounds, int group,
                                        const std::vector<float>* list, bool bipolar)
{
    auto d = std::make_unique<uikit::DialKnob> (proc.getState(), id, key, accent, list != nullptr ? (int) list->size() : 0);
    d->look.knurl = true;
    d->look.cap = capColour;
    d->look.bipolar = bipolar;
    if (list != nullptr)
        d->scale = labels (*list);
    else
        d->look.capScale = 0.7f;
    auto& ref = *d;
    content.addChildComponent (ref);
    ref.setBounds (bounds);
    groups[(size_t) group].push_back (&ref);
    owned.push_back (std::move (d));
    return ref;
}

uikit::LampSwitch& InductorEQEditor::lamp (const char* id, const char* key, juce::Rectangle<int> bounds, int group)
{
    auto s = std::make_unique<uikit::LampSwitch> (proc.getState(), id, key, accent);
    auto& ref = *s;
    content.addChildComponent (ref);
    ref.setBounds (bounds);
    groups[(size_t) group].push_back (&ref);
    owned.push_back (std::move (s));
    return ref;
}

void InductorEQEditor::addFixedLabel (const juce::String& text, juce::Rectangle<int> bounds, int group)
{
    auto l = std::make_unique<juce::Label> ("fixed", text);
    l->setFont (juce::Font (20.0f, juce::Font::bold));
    l->setColour (juce::Label::textColourId, textDim);
    l->setJustificationType (juce::Justification::centred);
    l->setInterceptsMouseClicks (false, false);
    content.addChildComponent (*l);
    l->setBounds (bounds);
    groups[(size_t) group].push_back (l.get());
    owned.push_back (std::move (l));
}

void InductorEQEditor::showModel (int model)
{
    if (model == shownModel)
        return;
    shownModel = model;
    for (int m = 0; m < 4; ++m)
    {
        panels[(size_t) m].setVisible (m == model);
        for (auto* c : groups[(size_t) m])
            c->setVisible (m == model);
    }
}

void InductorEQEditor::refreshCurve()
{
    Settings s;
    proc.readSettings (s);
    showSecond = s.model == kMastering && s.stereoMode != kLinked;
    double hash = s.model * 7.0 + s.stereoMode;
    for (int c = 0; c < 2; ++c)
    {
        eqkit::Spec sp[kStages];
        makeSpecs (s, c, sp);
        for (int i = 0; i < kStages; ++i)
        {
            bqOn[(size_t) c][(size_t) i] = sp[i].kind != eqkit::Kind::Off && (! sp[i].hasGain() || std::abs (sp[i].gainDb) > 1.0e-4);
            if (bqOn[(size_t) c][(size_t) i])
                bq[(size_t) c][(size_t) i] = eqkit::design (sp[i], proc.getCurrentSampleRate());
            hash += (c * 8 + i + 1) * (sp[i].freq * 0.001 + sp[i].gainDb + sp[i].q * 3.0 + (double) (int) sp[i].kind);
        }
    }
    if (hash != lastHash)
    {
        lastHash = hash;
        curve.repaint();
    }
}

void InductorEQEditor::timerCallback()
{
    showModel (juce::jlimit (0, 3, (int) std::lround (proc.getState().getRawParameterValue (ids::model)->load())));
    refreshCurve();
}
} // namespace ofx::inductoreq
