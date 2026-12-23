#include "LimiterEditor.h"

#include "LimiterIds.h"

namespace ofx::limiter
{
using namespace gui;
using namespace gui::theme;

namespace
{
    const juce::Colour kAccent { 0xffe0b84a }; // amber
    const juce::Colour kBandColours[5] { juce::Colour (0xffd9844a), juce::Colour (0xffe0b84a), juce::Colour (0xff7fb38a),
                                         juce::Colour (0xff6fa8d6), juce::Colour (0xffb08ad9) };
}

// ---------------------------------------------------------------------------------------- VSlider
VSlider::VSlider (juce::AudioProcessorValueTreeState& state, const juce::String& paramId,
                  const juce::String& key, juce::Colour accent)
    : captionKey (key)
{
    caption.setText (tr (captionKey), juce::dontSendNotification);
    caption.setFont (juce::Font (12.0f, juce::Font::bold));
    caption.setColour (juce::Label::textColourId, textDim);
    caption.setJustificationType (juce::Justification::centred);
    caption.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (caption);

    slider.setSliderStyle (juce::Slider::LinearVertical);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 74, 18);
    slider.setColour (juce::Slider::trackColourId, accent);
    slider.setColour (juce::Slider::thumbColourId, text);
    slider.setColour (juce::Slider::textBoxTextColourId, text);
    slider.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    if (auto* p = state.getParameter (paramId))
    {
        const auto unit = p->getLabel();
        slider.textFromValueFunction = [p, unit] (double v)
        {
            auto s = p->getText (p->convertTo0to1 ((float) v), 16);
            return unit.isNotEmpty() ? s + " " + unit : s;
        };
        slider.valueFromTextFunction = [p] (const juce::String& t) { return (double) p->convertFrom0to1 (p->getValueForText (t)); };
        slider.setDoubleClickReturnValue (true, (double) p->convertFrom0to1 (p->getDefaultValue()));
    }
    addAndMakeVisible (slider);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, paramId, slider);
}

void VSlider::resized()
{
    auto r = getLocalBounds();
    caption.setBounds (r.removeFromTop (16));
    slider.setBounds (r);
}

// ---------------------------------------------------------------------------------------- history
ReductionHistory::ReductionHistory()
{
    setInterceptsMouseClicks (false, false);
}

void ReductionHistory::push (float reductionDb)
{
    values[(size_t) writePos] = reductionDb;
    writePos = (writePos + 1) % kSize;
    repaint();
}

void ReductionHistory::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setColour (background);
    g.fillRoundedRectangle (r, 4.0f);

    // 18 dB normally; 48 dB (grid every 12) while the visible history goes deeper than 18 dB.
    const float deepest = *std::max_element (values.begin(), values.end());
    const float range = deepest > 18.0f ? 48.0f : 18.0f;
    const int step = deepest > 18.0f ? 12 : 6;
    g.setColour (border);
    g.setFont (juce::Font (10.0f));
    for (int db = 0; db <= (int) range; db += step)
    {
        const float y = r.getY() + r.getHeight() * (float) db / range;
        g.drawHorizontalLine ((int) y, r.getX(), r.getRight());
        g.setColour (textDim);
        g.drawText (juce::String (db), (int) r.getX() + 2, (int) y + 1, 24, 12, juce::Justification::left, false);
        g.setColour (border);
    }

    juce::Path area;
    area.startNewSubPath (r.getX(), r.getY());
    for (int i = 0; i < kSize; ++i)
    {
        const float v = std::clamp (values[(size_t) ((writePos + i) % kSize)], 0.0f, range);
        area.lineTo (r.getX() + r.getWidth() * (float) i / (float) (kSize - 1), r.getY() + r.getHeight() * v / range);
    }
    area.lineTo (r.getRight(), r.getY());
    area.closeSubPath();
    g.setColour (kAccent.withAlpha (0.35f));
    g.fillPath (area);
    g.setColour (kAccent);
    g.strokePath (area, juce::PathStrokeType (1.2f));
}

// ---------------------------------------------------------------------------------------- editor
LimiterEditor::LimiterEditor (LimiterProcessor& p)
    : OfxEditorBase (p, 860, 520),
      proc (p),
      header (p.getState(), p.getPresets(), "Limiter", kAccent),
      tabs ({ "tab.main", "tab.bands" }, kAccent),
      levelsPanel ("panel.levels", kAccent),
      historyPanel ("panel.history", kAccent),
      characterPanel ("panel.character", kAccent),
      ditherPanel ("panel.dither", kAccent),
      crossoverPanel ("panel.crossover", kAccent),
      inMeter (OfxMeter::Kind::Level, 2, "m.in"),
      outMeter (OfxMeter::Kind::Level, 2, "m.out"),
      grMeter (OfxMeter::Kind::Reduction, 1, "m.gr", kAccent)
{
    auto& st = p.getState();

    content.addAndMakeVisible (header);
    header.setBounds (0, 0, 860, 40);
    content.addAndMakeVisible (tabs);
    tabs.setBounds (8, 44, 260, 26);
    tabs.onChange = [this] (int page) { showPage (page); };

    auto place = [this] (juce::Component& c, juce::Rectangle<int> b, std::vector<juce::Component*>& page)
    {
        content.addAndMakeVisible (c);
        c.setBounds (b);
        page.push_back (&c);
    };
    auto knob = [&] (const char* id, const char* key, int x, int y, juce::Colour c, std::vector<juce::Component*>& page,
                     int w = 66, int h = 86) -> juce::Component*
    {
        auto k = std::make_unique<OfxKnob> (st, id, key, c);
        auto* raw = k.get();
        place (*k, { x, y, w, h }, page);
        controls.push_back (std::move (k));
        return raw;
    };
    auto toggle = [&] (const char* id, const char* key, int x, int y, int w, juce::Colour c, std::vector<juce::Component*>& page)
    {
        auto t = std::make_unique<OfxToggle> (st, id, key, c);
        place (*t, { x, y, w, 22 }, page);
        controls.push_back (std::move (t));
    };
    auto choice = [&] (const char* id, const char* key, int x, int y, int w, std::vector<juce::Component*>& page)
    {
        auto c = std::make_unique<OfxChoice> (st, id, key);
        place (*c, { x, y, w, 34 }, page);
        controls.push_back (std::move (c));
    };
    auto slider = [&] (const char* id, const char* key, int x)
    {
        auto s = std::make_unique<VSlider> (st, id, key, kAccent);
        place (*s, { x, 104, 76, 396 }, mainPage);
        controls.push_back (std::move (s));
    };

    // ------------------------------------------------------------ main page
    place (levelsPanel, { 8, 76, 262, 436 }, mainPage);
    slider (ids::threshold, "k.threshold", 16);
    slider (ids::ceiling, "k.ceiling", 98);
    slider (ids::release, "k.release", 180);

    place (historyPanel, { 278, 76, 396, 236 }, mainPage);
    place (history, { 288, 102, 376, 200 }, mainPage);

    place (characterPanel, { 278, 320, 396, 192 }, mainPage);
    choice (ids::mode, "c.mode", 288, 346, 110, mainPage);
    choice (ids::character, "c.character", 408, 346, 120, mainPage);
    choice (ids::autoRelease, "c.autoRelease", 538, 346, 126, mainPage);
    toggle (ids::truePeak, "t.truePeak", 288, 392, 120, kAccent, mainPage);
    toggle (ids::linkFaders, "t.link", 288, 418, 120, kAccent, mainPage);
    toggle (ids::autoGain, "t.autoGain", 288, 444, 120, kAccent, mainPage);
    knob (ids::softKnee, "k.knee", 450, 394, kAccent, mainPage);
    knob (ids::enhance, "k.enhance", 530, 394, kAccent, mainPage);

    place (ditherPanel, { 682, 320, 170, 192 }, mainPage);
    choice (ids::ditherBits, "c.bits", 692, 350, 150, mainPage);
    choice (ids::ditherShape, "c.shape", 692, 400, 150, mainPage);

    place (inMeter, { 700, 90, 40, 190 }, mainPage);
    place (outMeter, { 746, 90, 40, 190 }, mainPage);
    place (grMeter, { 792, 90, 40, 190 }, mainPage);
    truePeakLabel.setJustificationType (juce::Justification::centred);
    truePeakLabel.setColour (juce::Label::textColourId, text);
    truePeakLabel.setFont (juce::Font (12.0f, juce::Font::bold));
    truePeakLabel.setInterceptsMouseClicks (false, false);
    place (truePeakLabel, { 690, 286, 150, 20 }, mainPage);

    // ------------------------------------------------------------ multiband page
    place (crossoverPanel, { 8, 76, 844, 112 }, bandsPage);
    knob (ids::bandsN, "k.bands", 24, 98, kAccent, bandsPage);
    for (int k = 0; k < 4; ++k)
        knob (ids::xover[k], k == 0 ? "k.xover1" : k == 1 ? "k.xover2" : k == 2 ? "k.xover3" : "k.xover4",
              150 + 76 * k, 98, kAccent, bandsPage, 70);

    for (int b = 0; b < 5; ++b)
    {
        const int x = 8 + 170 * b;
        auto strip = std::make_unique<BandStrip> (st, b + 1, kBandColours[b], ids::bandSolo[b], "", "", "band.title");
        place (*strip, { x, 196, 164, 316 }, bandsPage);
        strips.push_back (std::move (strip));
        knob (ids::bandGain[b], "k.gain", x + 6, 222, kBandColours[b], bandsPage, 70);
        knob (ids::bandRelease[b], "k.bandRelease", x + 6, 308, kBandColours[b], bandsPage, 70);
        knob (ids::bandPriority[b], "k.priority", x + 6, 394, kBandColours[b], bandsPage, 70);
        auto meter = std::make_unique<OfxMeter> (OfxMeter::Kind::Reduction, 1, "m.gr", kBandColours[b]);
        place (*meter, { x + 90, 226, 60, 230 }, bandsPage);
        bandMeters.push_back (std::move (meter));
    }

    showPage (0);
    finishSetup();
    startTimerHz (30);
}

LimiterEditor::~LimiterEditor()
{
    stopTimer();
}

void LimiterEditor::showPage (int page)
{
    for (auto* c : mainPage)
        c->setVisible (page == 0);
    for (auto* c : bandsPage)
        c->setVisible (page == 1);
}

void LimiterEditor::refreshFromMeters()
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
    const float gr = juce::jmax (0.0f, m.take (kMeterReduction));
    grMeter.setValue (0, gr);
    history.push (gr);

    truePeakDb = juce::jmax (truePeakDb - 0.6f, level (kMeterTruePeak)); // slow fall-back
    truePeakLabel.setText (tr ("readout.truePeak") + ": " + (truePeakDb <= -99.0f ? juce::String ("-inf")
                                                                                   : juce::String (truePeakDb, 1)) + " dB",
                           juce::dontSendNotification);

    for (int b = 0; b < 5; ++b)
        bandMeters[(size_t) b]->setValue (0, juce::jmax (0.0f, m.take (kMeterBand0 + b)));
}
} // namespace ofx::limiter
