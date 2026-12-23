#include "TransferGraph.h"

#include "CompressorGateEngine.h"
#include "CompressorGateIds.h"

#include <ofx/dsp/GainComputer.h>

namespace ofx::compressorgate
{
using namespace gui::theme;

namespace
{
    constexpr float kMinDb = -90.0f;
    constexpr float kMaxDb = 0.0f;
}

TransferGraph::TransferGraph (juce::AudioProcessorValueTreeState& state) : apvts (state)
{
    setInterceptsMouseClicks (false, false);
}

void TransferGraph::setDetectorDb (float db)
{
    detectorDb = juce::jlimit (kMinDb, kMaxDb, db);
    repaint();
}

float TransferGraph::value (const char* id) const
{
    return apvts.getRawParameterValue (id)->load();
}

double TransferGraph::outputDb (double x) const
{
    namespace i = ids;
    double y = x;
    const bool compOn = value (i::compOn) > 0.5f;

    if (compOn)
    {
        const double thr = value (i::threshold), ratio = value (i::ratio), knee = value (i::knee);
        y += dsp::compressorGainDb (x, thr, ratio, knee);
        if (value (i::autoMakeup) > 0.5f)
            y -= 0.5 * dsp::compressorGainDb (-12.0, thr, ratio, knee);
    }

    if (value (i::gateOn) > 0.5f)
    {
        const double open = value (i::gateOpen), range = value (i::gateRange);
        if (x < open)
        {
            if ((int) value (i::gateMode) == kGate)
                y += range;
            else
                y += std::max (range, (1.0 - (double) value (i::expRatio)) * (open - x));
        }
    }

    return y + value (i::makeup);
}

void TransferGraph::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    g.setColour (panel);
    g.fillRoundedRectangle (bounds.reduced (0.5f), 6.0f);
    g.setColour (border);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 6.0f, 1.0f);

    g.setColour (copper);
    g.fillRoundedRectangle (10.0f, 9.0f, 3.0f, 10.0f, 1.5f);
    g.setColour (textDim);
    g.setFont (juce::Font (11.0f, juce::Font::bold));
    g.drawText (ofx::tr ("panel.transfer").toUpperCase(), 18, 6, 300, 16, juce::Justification::centredLeft, false);

    const float side = bounds.getHeight() - 38.0f;
    const auto plot = juce::Rectangle<float> (bounds.getCentreX() - side * 0.5f, bounds.getY() + 26.0f, side, side);

    auto toX = [&] (double db) { return plot.getX() + (float) ((db - kMinDb) / (kMaxDb - kMinDb)) * plot.getWidth(); };
    auto toY = [&] (double db) { return plot.getBottom() - (float) ((db - kMinDb) / (kMaxDb - kMinDb)) * plot.getHeight(); };

    g.setColour (background);
    g.fillRect (plot);

    // grid every 10 dB, labels every 20 dB
    g.setFont (juce::Font (9.0f));
    for (int db = (int) kMinDb; db <= (int) kMaxDb; db += 10)
    {
        const bool major = (db % 20) == 0;
        g.setColour (major ? border.brighter (0.15f) : border.withAlpha (0.6f));
        g.drawVerticalLine ((int) toX (db), plot.getY(), plot.getBottom());
        g.drawHorizontalLine ((int) toY (db), plot.getX(), plot.getRight());
        if (major && db > (int) kMinDb && db < (int) kMaxDb)
        {
            g.setColour (textDim);
            g.drawText (juce::String (db), (int) toX (db) - 12, (int) plot.getBottom() + 2, 24, 11,
                        juce::Justification::centred, false);
            g.drawText (juce::String (db), (int) plot.getX() - 28, (int) toY (db) - 5, 24, 10,
                        juce::Justification::centredRight, false);
        }
    }
    g.setColour (border);
    g.drawRect (plot, 1.0f);

    // reference diagonal (dashed)
    juce::Path diagonal;
    diagonal.startNewSubPath (plot.getX(), plot.getBottom());
    diagonal.lineTo (plot.getRight(), plot.getY());
    juce::Path dashed;
    const float dashes[] = { 4.0f, 4.0f };
    juce::PathStrokeType (1.0f).createDashedStroke (dashed, diagonal, dashes, 2);
    g.setColour (textDim.withAlpha (0.6f));
    g.fillPath (dashed);

    // curve (copper for the compressor part, sage where the gate/expander acts)
    const bool gateOn = value (ids::gateOn) > 0.5f;
    const double gateOpen = value (ids::gateOpen);
    juce::Path copperPath, sagePath;
    bool lastGate = false, started = false;
    for (int px = 0; px <= (int) plot.getWidth(); ++px)
    {
        const double inDb = kMinDb + (kMaxDb - kMinDb) * px / plot.getWidth();
        const double outDb = juce::jlimit ((double) kMinDb - 5.0, (double) kMaxDb + 5.0, outputDb (inDb));
        const float x = plot.getX() + (float) px;
        const float y = juce::jlimit (plot.getY() - 2.0f, plot.getBottom() + 2.0f, toY (outDb));
        const bool inGate = gateOn && inDb < gateOpen;
        auto& path = inGate ? sagePath : copperPath;
        if (! started || inGate != lastGate)
            path.startNewSubPath (x, y);
        else
            path.lineTo (x, y);
        started = true;
        lastGate = inGate;
    }

    {
        juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (plot.toNearestInt());
        g.setColour (copper);
        g.strokePath (copperPath, juce::PathStrokeType (2.0f));
        g.setColour (sage);
        g.strokePath (sagePath, juce::PathStrokeType (2.0f));

        // working point
        const double outAtDetector = outputDb (detectorDb);
        const float dx = toX (detectorDb);
        const float dy = toY (juce::jlimit ((double) kMinDb, (double) kMaxDb, outAtDetector));
        g.setColour (text);
        g.fillEllipse (dx - 5.0f, dy - 5.0f, 10.0f, 10.0f);
        g.setColour (value (ids::gateOn) > 0.5f && detectorDb < gateOpen ? sage : copper);
        g.fillEllipse (dx - 3.5f, dy - 3.5f, 7.0f, 7.0f);
    }

    // numeric read-outs on the right
    const double outAtDetector = outputDb (detectorDb);
    const double reduction = std::max (0.0, (double) detectorDb - outAtDetector + value (ids::makeup));
    const float tx = plot.getRight() + 24.0f;
    g.setFont (juce::Font (12.0f));
    auto line = [&] (const juce::String& label, const juce::String& val, float yy)
    {
        g.setColour (textDim);
        g.drawText (label, (int) tx, (int) yy, 80, 14, juce::Justification::centredLeft, false);
        g.setColour (text);
        g.drawText (val, (int) tx, (int) yy + 14, 100, 16, juce::Justification::centredLeft, false);
    };
    line (ofx::tr ("g.in"), juce::String (detectorDb, 1) + " dB", plot.getY() + 20.0f);
    line (ofx::tr ("g.out"), juce::String (juce::jmax (-99.9, outAtDetector), 1) + " dB", plot.getY() + 62.0f);
    line (ofx::tr ("g.gr"), juce::String (reduction, 1) + " dB", plot.getY() + 104.0f);
}
} // namespace ofx::compressorgate
