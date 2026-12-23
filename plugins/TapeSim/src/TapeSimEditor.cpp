#include "TapeSimEditor.h"

#include "TapeSimIds.h"

namespace ofx::tapesim
{
using namespace gui;
using namespace gui::theme;

namespace
{
    const juce::Colour kAccent { 0xffc8a56b };
}

void ReelView::setState (double turnsPerSecond, bool isRunning, double fluxDb)
{
    speed = turnsPerSecond;
    running = isRunning;
    flux = fluxDb;
}

void ReelView::advance (double seconds)
{
    if (running)
    {
        angle += seconds * speed * juce::MathConstants<double>::twoPi;
        repaint();
    }
}

void ReelView::drawReel (juce::Graphics& g, juce::Point<float> c, float r, float a, float tapeFraction)
{
    g.setColour (juce::Colour (0xff2b1f16).interpolatedWith (kAccent.darker (0.5f), 0.4f));
    g.fillEllipse (juce::Rectangle<float> (r * 2.0f * tapeFraction, r * 2.0f * tapeFraction).withCentre (c));
    g.setColour (panelRaised);
    g.fillEllipse (juce::Rectangle<float> (r * 1.1f, r * 1.1f).withCentre (c));
    g.setColour (kAccent);
    g.drawEllipse (juce::Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c), 1.5f);
    for (int k = 0; k < 3; ++k)
    {
        const float t = a + (float) k * juce::MathConstants<float>::twoPi / 3.0f;
        g.drawLine (c.x, c.y, c.x + std::cos (t) * r * 0.55f, c.y + std::sin (t) * r * 0.55f, 3.0f);
    }
    g.setColour (background);
    g.fillEllipse (juce::Rectangle<float> (r * 0.22f, r * 0.22f).withCentre (c));
}

void ReelView::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    const float r = juce::jmin (area.getHeight() * 0.42f, area.getWidth() * 0.22f);
    const auto left = juce::Point<float> (area.getWidth() * 0.27f, area.getCentreY());
    const auto right = juce::Point<float> (area.getWidth() * 0.73f, area.getCentreY());
    drawReel (g, left, r, (float) angle, 0.9f);
    drawReel (g, right, r, (float) angle, 0.6f);
    g.setColour (kAccent.withAlpha (0.8f));
    g.drawLine (left.x + r * 0.9f, left.y + r * 0.8f, right.x - r * 0.6f, right.y + r * 0.8f, 1.5f);
    g.setColour (flux > -6.0 ? meterHigh : flux > -18.0 ? meterMid : meterLow);
    g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre ({ area.getCentreX(), left.y + r * 0.8f }));
}

TapeSimEditor::TapeSimEditor (TapeSimProcessor& p)
    : OfxEditorBase (p, 980, 600),
      proc (p),
      header (p.getState(), p.getPresets(), "Tape Sim", kAccent),
      machinePanel ("panel.machine", kAccent),
      levelsPanel ("panel.levels", kAccent),
      tonePanel ("panel.tone", kAccent),
      motionPanel ("panel.motion", kAccent),
      qualityPanel ("panel.quality", kAccent),
      reelPanel ("panel.reels", kAccent),
      delayPanel ("panel.delay", kAccent),
      headsPanel ("panel.heads", kAccent),
      inMeter (OfxMeter::Kind::Level, 2, "m.in"),
      outMeter (OfxMeter::Kind::Level, 2, "m.out"),
      fluxMeter (OfxMeter::Kind::Level, 1, "m.flux")
{
    auto& st = p.getState();
    content.addAndMakeVisible (header);
    header.setBounds (0, 0, 980, 40);

    machinePanel.setBounds (8, 48, 240, 190);
    levelsPanel.setBounds (256, 48, 336, 190);
    tonePanel.setBounds (600, 48, 270, 190);
    reelPanel.setBounds (8, 246, 236, 118);
    motionPanel.setBounds (252, 246, 310, 118);
    qualityPanel.setBounds (570, 246, 300, 118);
    delayPanel.setBounds (8, 372, 964, 220);
    for (auto* c : { &machinePanel, &levelsPanel, &tonePanel, &reelPanel, &motionPanel, &qualityPanel, &delayPanel })
        content.addAndMakeVisible (*c);

    auto addTo = [&] (std::unique_ptr<juce::Component> c, int x, int y, int w, int h)
    {
        content.addAndMakeVisible (*c);
        c->setBounds (x, y, w, h);
        controls.push_back (std::move (c));
    };
    auto knob = [&] (const juce::String& id, const char* key, int x, int y, int w = 64, int h = 90)
    {
        auto k = std::make_unique<OfxKnob> (st, id, key, kAccent);
        if (juce::String (key).containsIgnoreCase ("pan"))
            k->setDoubleClickValue (0.0); // a pan always returns to the centre on double click
        addTo (std::move (k), x, y, w, h);
    };
    auto toggle = [&] (const juce::String& id, const char* key, int x, int y, int w = 104)
    {
        addTo (std::make_unique<OfxToggle> (st, id, key, kAccent), x, y, w, 20);
    };
    auto choice = [&] (const juce::String& id, const char* key, int x, int y, int w)
    {
        addTo (std::make_unique<OfxChoice> (st, id, key), x, y, w, 34);
    };

    // machine
    choice (ids::machine, "c.machine", 16, 86, 108);
    choice (ids::speed, "c.speed", 132, 86, 100);
    choice (ids::tapeType, "c.tapeType", 16, 134, 108);
    choice (ids::preEmphasis, "c.preEmphasis", 132, 134, 100);
    toggle (ids::linkIO, "t.linkIO", 16, 176, 224);
    toggle (ids::outClip, "t.outClip", 16, 204, 224);

    // levels and tape
    const char* levelIds[] = { ids::inputLevel, ids::saturation, ids::headroom, ids::bias, ids::outputLevel };
    const char* levelKeys[] = { "k.inputLevel", "k.saturation", "k.headroom", "k.bias", "k.outputLevel" };
    for (int k = 0; k < 5; ++k)
        knob (levelIds[k], levelKeys[k], 262 + k * 65, 106, 64, 100);

    // tone and noise
    const char* toneIds[] = { ids::headBump, ids::hiss, ids::asperity, ids::crosstalk };
    const char* toneKeys[] = { "k.headBump", "k.hiss", "k.asperity", "k.crosstalk" };
    for (int k = 0; k < 4; ++k)
        knob (toneIds[k], toneKeys[k], 606 + k * 65, 106, 64, 100);

    // transport
    content.addAndMakeVisible (reels);
    reels.setBounds (14, 270, 224, 88);

    // motion
    const char* motionIds[] = { ids::wowDepth, ids::wowRate, ids::flutterDepth, ids::flutterRate };
    const char* motionKeys[] = { "k.wowDepth", "k.wowRate", "k.flutterDepth", "k.flutterRate" };
    for (int k = 0; k < 4; ++k)
        knob (motionIds[k], motionKeys[k], 258 + k * 75, 272, 72, 90);

    // quality
    const char* qIds[] = { ids::motorQuality, ids::headQuality, ids::tapeQuality };
    const char* qKeys[] = { "k.motorQuality", "k.headQuality", "k.tapeQuality" };
    for (int k = 0; k < 3; ++k)
        knob (qIds[k], qKeys[k], 573 + k * 95, 272, 90, 90);

    // delay
    choice (ids::delayMode, "c.delayMode", 16, 400, 110);
    choice (ids::delaySync, "c.delaySync", 134, 400, 90);
    const char* dIds[] = { ids::delayTimeL, ids::delayTimeR, ids::delayFeedback, ids::delayHP, ids::delayLP, ids::delayWet };
    const char* dKeys[] = { "k.delayTimeL", "k.delayTimeR", "k.delayFeedback", "k.delayHP", "k.delayLP", "k.delayWet" };
    for (int k = 0; k < 6; ++k)
        knob (dIds[k], dKeys[k], 236 + k * 76, 392, 74, 90);
    for (int h = 0; h < kNumHeads; ++h)
    {
        const int x = 16 + h * 236;
        const auto n = h + 1;
        knob (ids::headLevel (n), ("k.headLevel" + std::to_string (n)).c_str(), x, 492, 74, 94);
        knob (ids::headPan (n), ("k.headPan" + std::to_string (n)).c_str(), x + 78, 492, 74, 94);
        knob (ids::headDistance (n), ("k.headDistance" + std::to_string (n)).c_str(), x + 156, 492, 74, 94);
    }

    content.addAndMakeVisible (inMeter);
    inMeter.setBounds (878, 52, 40, 186);
    content.addAndMakeVisible (outMeter);
    outMeter.setBounds (922, 52, 40, 186);
    content.addAndMakeVisible (fluxMeter);
    fluxMeter.setBounds (878, 246, 84, 118);

    finishSetup();
    startTimerHz (30);
}

TapeSimEditor::~TapeSimEditor()
{
    stopTimer();
}

void TapeSimEditor::timerCallback()
{
    auto& m = proc.getMeters();
    const float inL = m.take (kMeterInL), inR = m.take (kMeterInR);
    inMeter.setValue (0, juce::jmax (-100.0f, inL));
    inMeter.setValue (1, juce::jmax (-100.0f, inR));
    outMeter.setValue (0, juce::jmax (-100.0f, m.take (kMeterOutL)));
    outMeter.setValue (1, juce::jmax (-100.0f, m.take (kMeterOutR)));
    const float flux = m.take (kMeterFlux);
    fluxMeter.setValue (0, juce::jmax (-100.0f, flux));

    const int machine = (int) proc.getState().getRawParameterValue (ids::machine)->load();
    const int speed = (int) proc.getState().getRawParameterValue (ids::speed)->load();
    const double ips = machine == kCassette ? 1.875 : speed == kIps30 ? 30.0 : speed == kIps15 ? 15.0 : 7.5;
    reels.setState (0.35 + ips * 0.045, juce::jmax (inL, inR) > -80.0f, flux);
    reels.advance (1.0 / 30.0);
}
} // namespace ofx::tapesim
