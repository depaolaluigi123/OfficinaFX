#include "ResonanceSuppressorEditor.h"

namespace ofx::resonancesuppressor
{
using namespace gui;
using namespace gui::theme;

namespace
{
    constexpr int kW = 760, kH = 440;
    constexpr float kTopDb = 0.0f, kBottomDb = -120.0f;
    constexpr float kMaxRedDb = 30.0f;     // reduction drawn over ...
    constexpr float kRedHeight = 0.45f;    // ... this fraction of the graph height, hanging from the top
    const juce::Colour kAccent { 0xffd97a8b };
    const juce::Colour kLevelColour { 0xff8a93a0 };
} // namespace

// =========================================================================================== info line
void InfoLine::setHint (const juce::String& key)
{
    if (key == hintKey)
        return;
    hintKey = key;
    repaint();
}

void InfoLine::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.setColour (panelRaised);
    g.fillRoundedRectangle (b, 4.0f);
    g.setFont (juce::Font (12.0f));

    // legend on the right
    float x = b.getRight() - 12.0f;
    for (const auto& [key, colour] : { std::pair<const char*, juce::Colour> { "rs.curve.cut", kAccent },
                                       { "rs.curve.level", kLevelColour } })
    {
        const auto label = tr (key);
        const float w = (float) g.getCurrentFont().getStringWidth (label) + 4.0f;
        x -= w;
        g.setColour (text);
        g.drawText (label, juce::Rectangle<float> (x, 0.0f, w, b.getHeight()), juce::Justification::centredLeft, false);
        x -= 12.0f;
        g.setColour (colour);
        g.fillEllipse (x, b.getCentreY() - 3.5f, 7.0f, 7.0f);
        x -= 16.0f;
    }
    if (hintKey.isEmpty())
        return;
    g.setColour (text);
    g.drawText (tr (hintKey), juce::Rectangle<int> (12, 0, juce::jmax (0, (int) x - 20), getHeight()),
                juce::Justification::centredLeft, true);
}

// =========================================================================================== spectrum
SpectrumPanel::SpectrumPanel (juce::AudioProcessorValueTreeState& s, const AnalyzerData& d) : state (s), data (d)
{
    level.fill ((float) kFloorDb);
    reduction.fill (0.0f);
    refresh();
}

void SpectrumPanel::refresh()
{
    const unsigned frames = data.frames.load();
    idleTicks = frames == lastFrames ? idleTicks + 1 : 0;
    lastFrames = frames;
    const bool idle = idleTicks > 8; // the host stopped calling the plugin: let the curves fall
    for (size_t p = 0; p < (size_t) kPoints; ++p)
    {
        const float lv = idle ? (float) kFloorDb : data.level[p].load (std::memory_order_relaxed);
        const float rd = idle ? 0.0f : data.reduction[p].load (std::memory_order_relaxed);
        level[p] += (lv - level[p]) * (lv > level[p] ? 0.45f : 0.12f);
        reduction[p] += (rd - reduction[p]) * (rd > reduction[p] ? 0.5f : 0.15f);
    }
    repaint();
}

juce::Rectangle<float> SpectrumPanel::graph() const
{
    return getLocalBounds().toFloat().reduced (8.0f, 6.0f).withTrimmedLeft (28.0f).withTrimmedBottom (16.0f);
}

float SpectrumPanel::frequencyToX (double hz) const
{
    const auto r = graph();
    return r.getX() + r.getWidth() * scale.toNorm (hz);
}

double SpectrumPanel::xToFrequency (float x) const
{
    const auto r = graph();
    return scale.fromNorm (juce::jlimit (0.0f, 1.0f, (x - r.getX()) / r.getWidth()));
}

double SpectrumPanel::currentHz (int marker) const
{
    return (double) state.getRawParameterValue (marker == 1 ? ids::lowFreq : ids::highFreq)->load();
}

int SpectrumPanel::markerAt (float x) const
{
    const float dl = std::abs (x - frequencyToX (currentHz (1))), dh = std::abs (x - frequencyToX (currentHz (2)));
    constexpr float kReach = 8.0f;
    if (dl > kReach && dh > kReach)
        return 0;
    return dl <= dh ? 1 : 2;
}

void SpectrumPanel::setMarker (int marker, double hz)
{
    auto* param = state.getParameter (marker == 1 ? ids::lowFreq : ids::highFreq);
    if (param == nullptr)
        return;
    // the limits never cross: at least a quarter of an octave apart
    constexpr double kGap = 1.19;
    hz = marker == 1 ? juce::jmin (hz, currentHz (2) / kGap) : juce::jmax (hz, currentHz (1) * kGap);
    param->setValueNotifyingHost (param->convertTo0to1 ((float) hz)); // convertTo0to1 clamps to the range
}

void SpectrumPanel::mouseMove (const juce::MouseEvent& e)
{
    setMouseCursor (markerAt (e.position.x) != 0 ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
}

void SpectrumPanel::mouseDown (const juce::MouseEvent& e)
{
    dragging = markerAt (e.position.x);
    if (dragging != 0)
        if (auto* param = state.getParameter (dragging == 1 ? ids::lowFreq : ids::highFreq))
            param->beginChangeGesture();
}

void SpectrumPanel::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging != 0)
        setMarker (dragging, xToFrequency (e.position.x));
}

void SpectrumPanel::mouseUp (const juce::MouseEvent&)
{
    if (dragging != 0)
        if (auto* param = state.getParameter (dragging == 1 ? ids::lowFreq : ids::highFreq))
            param->endChangeGesture();
    dragging = 0;
}

void SpectrumPanel::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int marker = markerAt (e.position.x);
    if (marker == 0)
        return;
    if (auto* param = state.getParameter (marker == 1 ? ids::lowFreq : ids::highFreq))
    {
        param->beginChangeGesture();
        param->setValueNotifyingHost (param->getDefaultValue());
        param->endChangeGesture();
    }
}

juce::Point<float> SpectrumPanel::position (const Curve& values, int point, bool isReduction) const
{
    const auto r = graph();
    const float x = r.getX() + r.getWidth() * (float) point / (float) (kPoints - 1);
    if (isReduction)
        return { x, r.getY() + r.getHeight() * kRedHeight * juce::jlimit (0.0f, 1.0f, values[(size_t) point] / kMaxRedDb) };
    const float v = juce::jlimit (kBottomDb - 5.0f, kTopDb + 5.0f, values[(size_t) point]);
    return { x, juce::jmap (v, kBottomDb, kTopDb, r.getBottom(), r.getY()) };
}

juce::Path SpectrumPanel::line (const Curve& values, bool isReduction) const
{
    juce::Path path;
    path.startNewSubPath (position (values, 0, isReduction));
    for (int p = 1; p < kPoints; ++p)
        path.lineTo (position (values, p, isReduction));
    return path;
}

juce::Path SpectrumPanel::area (const Curve& values, bool isReduction) const
{
    const auto r = graph();
    auto path = line (values, isReduction);
    const float edge = isReduction ? r.getY() : r.getBottom();
    path.lineTo (position (values, kPoints - 1, isReduction).x, edge);
    path.lineTo (position (values, 0, isReduction).x, edge);
    path.closeSubPath();
    return path;
}

void SpectrumPanel::paint (juce::Graphics& g)
{
    const auto r = graph();
    g.setColour (background);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.0f);
    g.setColour (border);
    g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 6.0f, 1.0f);

    g.setFont (juce::Font (10.0f));
    for (int db = 0; db > (int) kBottomDb; db -= 30)
    {
        const float y = juce::jmap ((float) db, kBottomDb, kTopDb, r.getBottom(), r.getY());
        g.setColour (border);
        g.drawHorizontalLine ((int) y, r.getX(), r.getRight());
        g.setColour (textDim);
        g.drawText (juce::String (db), juce::Rectangle<float> (2.0f, juce::jmax (2.0f, y - 7.0f), 28.0f, 14.0f),
                    juce::Justification::centredRight, false);
    }
    for (int hz : { 50, 100, 200, 500, 1000, 2000, 5000, 10000 })
    {
        const float x = frequencyToX (hz);
        g.setColour (border);
        g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
        g.setColour (textDim);
        g.drawText (hz >= 1000 ? juce::String (hz / 1000) + " kHz" : juce::String (hz) + " Hz",
                    juce::Rectangle<float> (50.0f, 14.0f).withCentre ({ x, r.getBottom() + 9.0f }), juce::Justification::centred, false);
    }

    g.saveState();
    g.reduceClipRegion (r.toNearestInt());
    g.setColour (kLevelColour.withAlpha (0.25f));
    g.fillPath (area (level, false));
    g.setColour (kLevelColour);
    g.strokePath (line (level, false), juce::PathStrokeType (1.2f));
    g.setColour (kAccent.withAlpha (0.45f));
    g.fillPath (area (reduction, true));
    g.setColour (kAccent);
    g.strokePath (line (reduction, true), juce::PathStrokeType (1.4f));

    // outside the zone nothing is touched: darken it
    const float xl = juce::jlimit (r.getX(), r.getRight(), frequencyToX (currentHz (1)));
    const float xh = juce::jlimit (r.getX(), r.getRight(), frequencyToX (currentHz (2)));
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillRect (r.getX(), r.getY(), xl - r.getX(), r.getHeight());
    g.fillRect (xh, r.getY(), r.getRight() - xh, r.getHeight());
    g.restoreState();

    // the two markers, with their values
    g.setFont (juce::Font (11.0f, juce::Font::bold));
    for (int marker = 1; marker <= 2; ++marker)
    {
        const double hz = currentHz (marker);
        const float x = frequencyToX (hz);
        g.setColour (kAccent);
        g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
        const auto label = core::formatFrequency ((float) hz);
        const float w = (float) g.getCurrentFont().getStringWidth (label) + 10.0f;
        // the label sits inside the zone, next to the marker
        const float lx = marker == 1 ? juce::jmin (x + 2.0f, r.getRight() - w) : juce::jmax (x - 2.0f - w, r.getX());
        const auto box = juce::Rectangle<float> (lx, r.getBottom() - 20.0f, w, 16.0f);
        g.setColour (background.withAlpha (0.85f));
        g.fillRoundedRectangle (box, 3.0f);
        g.setColour (kAccent);
        g.drawText (label, box, juce::Justification::centred, false);
        g.fillRoundedRectangle (juce::Rectangle<float> (6.0f, 12.0f).withCentre ({ x, r.getBottom() - 30.0f }), 2.0f);
    }
}

// =========================================================================================== editor
ResonanceSuppressorEditor::ResonanceSuppressorEditor (ResonanceSuppressorProcessor& p)
    : OfxEditorBase (p, kW, kH),
      proc (p),
      header (p.getState(), p.getPresets(), "Resonance Suppressor", kAccent),
      spectrum (p.getState(), p.getAnalyzer()),
      detectPanel ("rs.panel.detect", kAccent),
      timePanel ("rs.panel.time", kAccent),
      outputPanel ("rs.panel.output", kAccent),
      listen (p.getState(), ids::monitor, "rs.listen"),
      notes (p.getState(), ids::notes, "rs.notes", kAccent),
      depth (p.getState(), ids::depth, "rs.depth", kAccent),
      sharpness (p.getState(), ids::sharpness, "rs.sharpness", kAccent),
      selectivity (p.getState(), ids::selectivity, "rs.selectivity", kAccent),
      attack (p.getState(), ids::attack, "rs.attack", kAccent),
      release (p.getState(), ids::release, "rs.release", kAccent),
      link (p.getState(), ids::link, "rs.link", kAccent),
      mix (p.getState(), ids::mix, "rs.mix", kAccent),
      gain (p.getState(), ids::outGain, "rs.gain", kAccent),
      meterIn (OfxMeter::Kind::Level, 2, "rs.meter.in"),
      meterOut (OfxMeter::Kind::Level, 2, "rs.meter.out")
{
    auto place = [this] (juce::Component& c, int x, int y, int w, int h)
    {
        content.addAndMakeVisible (c);
        c.setBounds (x, y, w, h);
    };
    place (header, 0, 0, kW, 40);
    place (info, 8, 50, 456, 28);
    place (notes, 472, 52, 144, 24);
    place (listen, 620, 44, 132, 40);

    place (meterIn, 8, 90, 36, 204);
    place (spectrum, 48, 90, 664, 204);
    place (meterOut, 716, 90, 36, 204);

    place (detectPanel, 8, 302, 262, 130);
    place (depth, 14, 326, 82, 100);
    place (sharpness, 96, 326, 82, 100);
    place (selectivity, 178, 326, 86, 100);

    place (timePanel, 278, 302, 180, 130);
    place (attack, 284, 326, 82, 100);
    place (release, 366, 326, 86, 100);

    place (outputPanel, 466, 302, 286, 130);
    place (link, 472, 326, 88, 100);
    place (mix, 560, 326, 88, 100);
    place (gain, 648, 326, 98, 100);

    finishSetup();
    refresh();
    startTimerHz (30);
}

ResonanceSuppressorEditor::~ResonanceSuppressorEditor()
{
    stopTimer();
}

void ResonanceSuppressorEditor::refresh()
{
    auto& m = proc.getMeters();
    meterIn.setValue (0, juce::jmax (-100.0f, m.take (kMeterInL)));
    meterIn.setValue (1, juce::jmax (-100.0f, m.take (kMeterInR)));
    meterOut.setValue (0, juce::jmax (-100.0f, m.take (kMeterOutL)));
    meterOut.setValue (1, juce::jmax (-100.0f, m.take (kMeterOutR)));
    spectrum.refresh();
    info.setHint (proc.getState().getRawParameterValue (ids::monitor)->load() > 0.5f ? "rs.hint.removed" : "rs.hint.zone");
}
} // namespace ofx::resonancesuppressor
