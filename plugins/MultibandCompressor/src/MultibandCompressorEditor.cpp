#include "MultibandCompressorEditor.h"

#include "MultibandCompressorIds.h"

namespace ofx::multibandcompressor
{
using namespace gui;
using namespace gui::theme;

namespace
{
    const juce::Colour kAccent { 0xff5fb3a8 }; // teal
    const juce::Colour kBandColours[kMaxBands] { juce::Colour (0xffd9844a), juce::Colour (0xffe0b84a),
                                                 juce::Colour (0xff7fb38a), juce::Colour (0xff6fa8d6),
                                                 juce::Colour (0xffb08ad9), juce::Colour (0xffd97a9a) };
    const juce::Colour kDynColours[kNumDyn] { juce::Colour (0xfff2f2f2), juce::Colour (0xffbfe3ff) };
    constexpr float kDynRangeDb = 24.0f;
} // namespace

// ---------------------------------------------------------------------------------------- display
BandDisplay::BandDisplay (juce::AudioProcessorValueTreeState& s) : apvts (s) {}

float BandDisplay::value (const char* id) const
{
    return apvts.getRawParameterValue (id)->load();
}

void BandDisplay::setParam (const char* id, float v)
{
    if (auto* p = apvts.getParameter (id))
        p->setValueNotifyingHost (p->convertTo0to1 (v));
}

void BandDisplay::gesture (const char* id, bool begin)
{
    if (auto* p = apvts.getParameter (id))
    {
        if (begin)
            p->beginChangeGesture();
        else
            p->endChangeGesture();
    }
}

void BandDisplay::setGains (const float* b, const float* d)
{
    for (int i = 0; i < kMaxBands; ++i)
        bandGain[i] = b[i];
    for (int i = 0; i < kNumDyn; ++i)
        dynGain[i] = d[i];
    repaint();
}

juce::Rectangle<float> BandDisplay::plotArea() const
{
    return getLocalBounds().toFloat().reduced (12.0f, 8.0f).withTrimmedBottom (14.0f);
}

int BandDisplay::numBands() const
{
    return juce::jlimit (2, kMaxBands, juce::roundToInt (value (ids::bands)));
}

void BandDisplay::effectiveCrossovers (double* out) const
{
    double prev = 0.0;
    for (int i = 0; i < 5; ++i)
    {
        double f = juce::jlimit (20.0, 20000.0, (double) value (ids::xover[i]));
        if (i > 0)
            f = juce::jmax (f, prev * 1.2599);
        out[i] = f;
        prev = f;
    }
}

float BandDisplay::crossoverX (int index) const
{
    double f[5];
    effectiveCrossovers (f);
    const auto r = plotArea();
    return r.getX() + r.getWidth() * scale.toNorm (f[index]);
}

juce::Point<float> BandDisplay::dynNodePosition (int index) const
{
    const auto r = plotArea();
    const float x = r.getX() + r.getWidth() * scale.toNorm (value (ids::dynFreq[index]));
    const float g = juce::jlimit (-kDynRangeDb, kDynRangeDb, value (ids::dynGain[index]));
    return { x, r.getCentreY() - g / kDynRangeDb * r.getHeight() * 0.5f };
}

void BandDisplay::paint (juce::Graphics& g)
{
    const auto full = getLocalBounds().toFloat();
    g.setColour (panel);
    g.fillRoundedRectangle (full, 6.0f);
    g.setColour (border);
    g.drawRoundedRectangle (full.reduced (0.5f), 6.0f, 1.0f);

    const auto r = plotArea();
    auto xOf = [&] (double hz) { return r.getX() + r.getWidth() * scale.toNorm (hz); };

    // band regions with their gain change (bars from the top)
    const int nb = numBands();
    double f[5];
    effectiveCrossovers (f);
    for (int b = 0; b < nb; ++b)
    {
        const float x0 = b == 0 ? r.getX() : xOf (f[b - 1]);
        const float x1 = b == nb - 1 ? r.getRight() : xOf (f[b]);
        const juce::Rectangle<float> area (x0, r.getY(), x1 - x0, r.getHeight());
        g.setColour (kBandColours[b].withAlpha (0.10f));
        g.fillRect (area);
        const float h = juce::jlimit (0.0f, 1.0f, std::abs (bandGain[b]) / 18.0f) * r.getHeight() * 0.5f;
        g.setColour (kBandColours[b].withAlpha (0.55f));
        g.fillRect (area.withHeight (h).reduced (2.0f, 0.0f));
        g.setColour (kBandColours[b]);
        g.setFont (juce::Font (11.0f, juce::Font::bold));
        g.drawText (tr ("band.title") + " " + juce::String (b + 1), area.toNearestInt().withTrimmedTop ((int) area.getHeight() - 18),
                    juce::Justification::centred, false);
    }

    // grid
    g.setFont (juce::Font (10.0f));
    for (double hz : { 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 })
    {
        g.setColour (border);
        g.drawVerticalLine ((int) xOf (hz), r.getY(), r.getBottom());
        g.setColour (textDim);
        g.drawText (hz >= 1000.0 ? juce::String (hz / 1000.0, 0) + "k" : juce::String (hz, 0), (int) xOf (hz) - 20,
                    (int) r.getBottom() + 1, 40, 12, juce::Justification::centred, false);
    }
    g.setColour (border);
    g.drawHorizontalLine ((int) r.getCentreY(), r.getX(), r.getRight());

    // crossover handles
    for (int i = 0; i < nb - 1; ++i)
    {
        const float x = xOf (f[i]);
        g.setColour (text.withAlpha (0.8f));
        g.drawLine (x, r.getY(), x, r.getBottom(), dragCrossover == i ? 2.5f : 1.5f);
        g.fillRoundedRectangle (x - 4.0f, r.getY(), 8.0f, 14.0f, 2.0f);
    }

    // dynamic nodes
    for (int d = 0; d < kNumDyn; ++d)
    {
        const bool on = value (ids::dynOn[d]) > 0.5f;
        const auto pos = dynNodePosition (d);
        g.setColour (kDynColours[d].withAlpha (on ? 1.0f : 0.35f));
        g.drawEllipse (pos.x - 7.0f, pos.y - 7.0f, 14.0f, 14.0f, 2.0f);
        if (on)
            g.fillEllipse (pos.x - 3.0f, pos.y - 3.0f, 6.0f, 6.0f);
        g.setFont (juce::Font (10.0f, juce::Font::bold));
        g.drawText (juce::String (d + 1), (int) pos.x - 10, (int) pos.y - 22, 20, 12, juce::Justification::centred, false);
    }
}

void BandDisplay::mouseDown (const juce::MouseEvent& e)
{
    dragCrossover = dragDyn = -1;
    const auto p = e.position;
    float best = 12.0f;
    for (int d = 0; d < kNumDyn; ++d)
    {
        const float dist = p.getDistanceFrom (dynNodePosition (d));
        if (dist < best)
        {
            best = dist;
            dragDyn = d;
        }
    }
    if (dragDyn >= 0)
    {
        if (e.mods.isPopupMenu() || e.getNumberOfClicks() > 1)
            setParam (ids::dynOn[dragDyn], value (ids::dynOn[dragDyn]) > 0.5f ? 0.0f : 1.0f);
        gesture (ids::dynFreq[dragDyn], true);
        gesture (ids::dynGain[dragDyn], true);
        return;
    }
    for (int i = 0; i < numBands() - 1; ++i)
        if (std::abs (p.x - crossoverX (i)) < 6.0f)
        {
            dragCrossover = i;
            gesture (ids::xover[i], true);
            return;
        }
}

void BandDisplay::mouseDrag (const juce::MouseEvent& e)
{
    const auto r = plotArea();
    const float nx = juce::jlimit (0.0f, 1.0f, (e.position.x - r.getX()) / r.getWidth());
    const double hz = juce::jlimit (20.0, 20000.0, scale.fromNorm (nx));
    if (dragCrossover >= 0)
    {
        setParam (ids::xover[dragCrossover], (float) hz);
        repaint();
    }
    else if (dragDyn >= 0)
    {
        const float gain = juce::jlimit (-kDynRangeDb, kDynRangeDb,
                                         (r.getCentreY() - e.position.y) / (r.getHeight() * 0.5f) * kDynRangeDb);
        setParam (ids::dynFreq[dragDyn], (float) hz);
        setParam (ids::dynGain[dragDyn], gain);
        repaint();
    }
}

void BandDisplay::mouseUp (const juce::MouseEvent&)
{
    if (dragCrossover >= 0)
        gesture (ids::xover[dragCrossover], false);
    if (dragDyn >= 0)
    {
        gesture (ids::dynFreq[dragDyn], false);
        gesture (ids::dynGain[dragDyn], false);
    }
    dragCrossover = dragDyn = -1;
}

// ---------------------------------------------------------------------------------------- editor
MultibandCompressorEditor::MultibandCompressorEditor (MultibandCompressorProcessor& p)
    : OfxEditorBase (p, 1000, 690),
      proc (p),
      header (p.getState(), p.getPresets(), "Multiband Compressor", kAccent),
      display (p.getState()),
      tabs ({ "tab.bands", "tab.dynamic" }, kAccent),
      globalPanel ("panel.global", kAccent),
      dyn1Panel ("panel.dyn1", kDynColours[0]),
      dyn2Panel ("panel.dyn2", kDynColours[1]),
      inMeter (OfxMeter::Kind::Level, 2, "m.in"),
      outMeter (OfxMeter::Kind::Level, 2, "m.out")
{
    auto& st = p.getState();

    content.addAndMakeVisible (header);
    header.setBounds (0, 0, 1000, 40);
    content.addAndMakeVisible (display);
    display.setBounds (8, 48, 780, 230);
    content.addAndMakeVisible (tabs);
    tabs.setBounds (8, 284, 300, 26);
    tabs.onChange = [this] (int page) { showPage (page); };

    auto place = [this] (juce::Component& c, juce::Rectangle<int> b, std::vector<juce::Component*>* page)
    {
        content.addAndMakeVisible (c);
        c.setBounds (b);
        if (page != nullptr)
            page->push_back (&c);
    };
    auto knob = [&] (const char* id, const char* key, int x, int y, juce::Colour c, std::vector<juce::Component*>* page,
                     int w = 60, int h = 76)
    {
        auto k = std::make_unique<OfxKnob> (st, id, key, c);
        place (*k, { x, y, w, h }, page);
        controls.push_back (std::move (k));
    };
    auto toggle = [&] (const char* id, const char* key, int x, int y, int w, juce::Colour c, std::vector<juce::Component*>* page)
    {
        auto t = std::make_unique<OfxToggle> (st, id, key, c);
        place (*t, { x, y, w, 22 }, page);
        controls.push_back (std::move (t));
    };
    auto choice = [&] (const char* id, const char* key, int x, int y, int w, std::vector<juce::Component*>* page)
    {
        auto c = std::make_unique<OfxChoice> (st, id, key);
        place (*c, { x, y, w, 34 }, page);
        controls.push_back (std::move (c));
    };

    // ------------------------------------------------------------ global column
    place (globalPanel, { 796, 48, 196, 634 }, nullptr);
    choice (ids::xoverMode, "c.xoverMode", 806, 76, 176, nullptr);
    choice (ids::releaseMode, "c.releaseMode", 806, 116, 176, nullptr);
    choice (ids::character, "c.character", 806, 156, 176, nullptr);
    choice (ids::scSource, "c.scSource", 806, 196, 176, nullptr);
    knob (ids::bands, "k.bands", 806, 240, kAccent, nullptr, 84, 80);
    knob (ids::knee, "k.knee", 898, 240, kAccent, nullptr, 84, 80);
    knob (ids::lookahead, "k.lookahead", 806, 326, kAccent, nullptr, 84, 80);
    knob (ids::mix, "k.mix", 898, 326, kAccent, nullptr, 84, 80);
    knob (ids::outGain, "k.output", 806, 412, kAccent, nullptr, 84, 80);
    place (inMeter, { 810, 500, 72, 174 }, nullptr);
    place (outMeter, { 900, 500, 72, 174 }, nullptr);

    // ------------------------------------------------------------ band strips
    const char* bandKnobIds[6][6];
    for (int b = 0; b < kMaxBands; ++b)
    {
        const int x = 8 + 130 * b;
        auto strip = std::make_unique<BandStrip> (st, b + 1, kBandColours[b], ids::solo[b], ids::mute[b], ids::bypass[b],
                                                  "band.title");
        place (*strip, { x, 316, 126, 366 }, &bandsPage);
        strips.push_back (std::move (strip));
        (void) bandKnobIds;
        const struct { const char* id; const char* key; } k[6] = {
            { ids::thr[b], "k.thr" }, { ids::range[b], "k.range" }, { ids::ratio[b], "k.ratio" },
            { ids::attack[b], "k.attack" }, { ids::release[b], "k.release" }, { ids::gain[b], "k.gain" } };
        for (int i = 0; i < 6; ++i)
            knob (k[i].id, k[i].key, x + 4 + 61 * (i % 2), 342 + 76 * (i / 2), kBandColours[b], &bandsPage, 60, 76);
        choice (ids::sc[b], "c.sc", x + 8, 572, 110, &bandsPage);
    }

    // ------------------------------------------------------------ dynamic bands
    for (int d = 0; d < kNumDyn; ++d)
    {
        const int x = 8 + 394 * d;
        place (d == 0 ? dyn1Panel : dyn2Panel, { x, 316, 386, 366 }, &dynPage);
        const auto c = kDynColours[d];
        toggle (ids::dynOn[d], "t.on", x + 14, 346, 90, c, &dynPage);
        toggle (ids::dynSolo[d], "gui.solo", x + 120, 346, 90, c, &dynPage);
        const struct { const char* id; const char* key; } k[8] = {
            { ids::dynFreq[d], "k.freq" }, { ids::dynQ[d], "k.q" }, { ids::dynThr[d], "k.thr" },
            { ids::dynRange[d], "k.range" }, { ids::dynAttack[d], "k.attack" }, { ids::dynRelease[d], "k.release" },
            { ids::dynGain[d], "k.gain" } };
        for (int i = 0; i < 7; ++i)
            knob (k[i].id, k[i].key, x + 14 + 90 * (i % 4), 386 + 100 * (i / 4), c, &dynPage, 80, 90);
    }

    showPage (0);
    finishSetup();
    startTimerHz (30);
}

MultibandCompressorEditor::~MultibandCompressorEditor()
{
    stopTimer();
}

void MultibandCompressorEditor::showPage (int page)
{
    for (auto* c : bandsPage)
        c->setVisible (page == 0);
    for (auto* c : dynPage)
        c->setVisible (page == 1);
}

void MultibandCompressorEditor::refreshFromMeters()
{
    auto& m = proc.getMeters();
    auto level = [&m] (int slot)
    {
        const float v = m.take (slot);
        return v < -150.0f ? -100.0f : v;
    };
    inMeter.setValue (0, level (kMeterInL));
    inMeter.setValue (1, level (kMeterInR));
    outMeter.setValue (0, level (kMeterOutL));
    outMeter.setValue (1, level (kMeterOutR));
    for (int b = 0; b < kMaxBands; ++b)
        gainsBand[b] = juce::jmax (0.0f, m.take (kMeterBand0 + b));
    for (int d = 0; d < kNumDyn; ++d)
        gainsDyn[d] = juce::jmax (0.0f, m.take (kMeterDyn0 + d));
    display.setGains (gainsBand, gainsDyn);
}
} // namespace ofx::multibandcompressor
