#include "ClickReducerGraphs.h"

namespace ofx::clickreducer
{
using namespace gui::theme;

namespace
{
constexpr float kTopDb = 60.0f;

float levelOf (const Column& c, Kind k) { return k == Kind::pop ? c.popLevel : c.clickLevel; }
int countOf (const Column& c, Kind k)
{
    return k == Kind::pop ? c.popCount : k == Kind::click ? c.clickCount : c.crackleCount;
}
juce::Colour colourOf (Kind k) { return k == Kind::pop ? kPopColour : k == Kind::click ? kClickColour : kCrackleColour; }
} // namespace

// ------------------------------------------------------------------------------------------ WaveView
WaveView::WaveView (const ColumnHistory& h) : history (h)
{
    freeze.setClickingTogglesState (true);
    addAndMakeVisible (freeze);
    freeze.onClick = [this] {
        const_cast<ColumnHistory&> (history).setFrozen (freeze.getToggleState());
        repaint();
    };
    languageChanged();
}

void WaveView::languageChanged()
{
    freeze.setButtonText (ofx::tr ("g.freeze"));
    repaint();
}

void WaveView::resized()
{
    freeze.setBounds (getWidth() - 96, 3, 92, 20);
}

void WaveView::paint (juce::Graphics& g)
{
    const auto all = getLocalBounds().toFloat();
    g.setColour (background);
    g.fillRoundedRectangle (all, 6.0f);
    g.setColour (border);
    g.drawRoundedRectangle (all.reduced (0.5f), 6.0f, 1.0f);

    const float x0 = 8.0f, x1 = all.getRight() - 8.0f;
    const float topY = 44.0f, botY = all.getBottom() - 18.0f, midY = 0.5f * (topY + botY), half = 0.5f * (botY - topY);
    const float colW = (x1 - x0) / (float) ColumnHistory::kColumns;
    const int n = history.size();

    // time grid
    g.setFont (juce::Font (10.0f));
    for (int s = 0; s <= 4; ++s)
    {
        const float x = x1 - (float) s * 200.0f * colW;
        g.setColour (border);
        g.drawVerticalLine ((int) x, topY, botY);
        g.setColour (textDim);
        g.drawText (s == 0 ? "0" : "-" + juce::String (s) + " s", juce::Rectangle<float> (40.0f, 14.0f).withCentre ({ x, botY + 9.0f }),
                    juce::Justification::centred, false);
    }
    g.setColour (border);
    g.drawHorizontalLine ((int) midY, x0, x1);

    float ref = 0.05f;
    for (int k = 0; k < n; ++k)
        ref = std::max ({ ref, std::abs (history.at (k).inMax), std::abs (history.at (k).inMin) });
    ref *= 1.05f;
    g.setColour (textDim);
    g.drawText (juce::String (juce::roundToInt (20.0 * std::log10 ((double) ref))) + " dB", juce::Rectangle<float> (x0 + 2.0f, topY, 60.0f, 12.0f),
                juce::Justification::centredLeft, false);

    auto yOf = [&] (float v) { return midY - juce::jlimit (-1.0f, 1.0f, v / ref) * half; };
    const float xStart = x1 - (float) n * colW;
    for (int k = 0; k < n; ++k)
    {
        const auto& c = history.at (k);
        const float x = xStart + (float) k * colW;
        const float w = std::max (1.0f, colW);
        g.setColour (textDim.withAlpha (0.35f));
        g.fillRect (x, yOf (c.inMax), w, std::max (1.0f, yOf (c.inMin) - yOf (c.inMax)));
        g.setColour (sage);
        g.fillRect (x, yOf (c.outMax), w, std::max (1.0f, yOf (c.outMin) - yOf (c.outMax)));
        if (c.removed > 1.0e-5f)
        {
            const float hh = std::max (2.0f, std::abs (yOf (c.removed) - midY));
            g.setColour (copper);
            g.fillRect (x, midY - hh, w, 2.0f * hh);
        }
        const float cx = x + 0.5f * w;
        const Kind kinds[3] = { Kind::pop, Kind::click, Kind::crackle };
        for (int r = 0; r < 3; ++r)
            if (countOf (c, kinds[r]) > 0)
            {
                g.setColour (colourOf (kinds[r]));
                g.fillEllipse (cx - 3.0f, 24.0f + 7.0f * (float) r, 6.0f, 6.0f);
            }
    }

    // legend, in one row at the top
    float x = x0 + 4.0f;
    g.setFont (juce::Font (11.0f));
    const std::pair<const char*, juce::Colour> legend[] = { { "g.output", sage },       { "g.removed", copper },
                                                            { "g.pop", kPopColour },    { "g.click", kClickColour },
                                                            { "g.crackle", kCrackleColour } };
    for (const auto& [key, colour] : legend)
    {
        const auto label = ofx::tr (key);
        const float w = (float) g.getCurrentFont().getStringWidth (label) + 4.0f;
        g.setColour (colour);
        g.fillEllipse (x, 9.0f, 7.0f, 7.0f);
        g.setColour (text);
        g.drawText (label, juce::Rectangle<float> (x + 11.0f, 6.0f, w, 14.0f), juce::Justification::centredLeft, false);
        x += w + 26.0f;
    }
}

// -------------------------------------------------------------------------------------- DetectorView
DetectorView::DetectorView (const ColumnHistory& h, juce::AudioProcessorValueTreeState& state, Kind k, const char* onId,
                            const char* thrId)
    : history (h), kind (k), onParam (state.getRawParameterValue (onId)), thrParam (state.getRawParameterValue (thrId))
{
    setInterceptsMouseClicks (false, false);
}

void DetectorView::paint (juce::Graphics& g)
{
    const auto all = getLocalBounds().toFloat();
    g.setColour (background);
    g.fillRoundedRectangle (all, 5.0f);
    g.setColour (border);
    g.drawRoundedRectangle (all.reduced (0.5f), 5.0f, 1.0f);

    const bool on = onParam->load() > 0.5f;
    const auto colour = colourOf (kind);
    const auto plot = juce::Rectangle<float> (30.0f, 5.0f, all.getWidth() - 36.0f, all.getHeight() - 10.0f);
    auto yOf = [&] (float db) { return plot.getBottom() - plot.getHeight() * juce::jlimit (0.0f, 1.0f, db / kTopDb); };
    const int n = history.size();
    const float colW = plot.getWidth() / (float) ColumnHistory::kColumns;
    const float xStart = plot.getRight() - (float) n * colW;

    g.setFont (juce::Font (9.0f));
    for (int db = 0; db <= 60; db += 20)
    {
        g.setColour (border);
        g.drawHorizontalLine ((int) yOf ((float) db), plot.getX(), plot.getRight());
        g.setColour (textDim);
        g.drawText (juce::String (db), juce::Rectangle<float> (2.0f, yOf ((float) db) - 6.0f, 25.0f, 12.0f),
                    juce::Justification::centredRight, false);
    }

    if (! on)
        g.beginTransparencyLayer (0.45f);

    const double boostDb = (n > 0 && history.at (n - 1).boost) ? 6.0206 : 0.0;
    const double knob = (double) thrParam->load();
    const float thr = (float) ((kind == Kind::pop ? effectivePopThreshold (knob) : effectiveThreshold (knob)) + boostDb);
    const float ty = yOf (thr);
    int events = 0;
    juce::Path line;
    for (int k = 0; k < n; ++k)
    {
        const auto& c = history.at (k);
        const float x = xStart + (float) k * colW, w = std::max (1.0f, colW);
        const float lvl = juce::jlimit (0.0f, kTopDb, levelOf (c, kind));
        const float ly = yOf (lvl);
        if (lvl > thr)
        {
            g.setColour (colour.withAlpha (0.8f));
            g.fillRect (x, ly, w, ty - ly);
        }
        if (k == 0)
            line.startNewSubPath (x, ly);
        else
            line.lineTo (x, ly);
        const int cnt = countOf (c, kind);
        events += cnt;
        if (cnt > 0)
        {
            g.setColour (text);
            g.fillRect (x, plot.getY(), w, 4.0f);
        }
    }
    g.setColour (textDim.brighter (0.4f));
    g.strokePath (line, juce::PathStrokeType (1.0f));
    g.setColour (colour);
    g.drawHorizontalLine ((int) ty, plot.getX(), plot.getRight());
    g.drawHorizontalLine ((int) ty + 1, plot.getX(), plot.getRight());
    if (! on)
        g.endTransparencyLayer();

    const float secs = std::max (0.5f, (float) n * (float) kColumnSeconds);
    g.setFont (juce::Font (11.0f, juce::Font::bold));
    g.setColour (on ? text : textDim);
    g.drawText (juce::String ((float) events / secs, 1) + " /s", juce::Rectangle<float> (plot.getRight() - 70.0f, plot.getY() + 4.0f, 66.0f, 14.0f),
                juce::Justification::centredRight, false);
}
} // namespace ofx::clickreducer
