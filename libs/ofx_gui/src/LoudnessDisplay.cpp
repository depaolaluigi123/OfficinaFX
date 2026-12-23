#include <ofx/gui/LoudnessDisplay.h>

namespace ofx::gui
{
using namespace theme;

LoudnessDisplay::LoudnessDisplay (juce::Colour a) : accent (a)
{
    resetButton.setButtonText (tr ("gui.reset"));
    resetButton.onClick = [this]
    {
        if (onReset)
            onReset();
    };
    addAndMakeVisible (resetButton);
}

void LoudnessDisplay::languageChanged()
{
    resetButton.setButtonText (tr ("gui.reset"));
    repaint();
}

void LoudnessDisplay::setValues (const Values& v)
{
    values = v;
    repaint();
}

juce::String LoudnessDisplay::formatValue (double value, int decimals)
{
    return value <= -119.9 ? juce::String ("-inf") : juce::String (value, decimals);
}

void LoudnessDisplay::resized()
{
    resetButton.setBounds (getLocalBounds().removeFromBottom (22).removeFromRight (64).reduced (0, 1));
}

void LoudnessDisplay::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (panel);
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (border);
    g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, 1.0f);
    r.reduce (8.0f, 6.0f);

    // momentary bar: -60 .. 0 LUFS
    auto bar = r.removeFromTop (14.0f);
    g.setColour (background);
    g.fillRoundedRectangle (bar, 3.0f);
    const float f = juce::jlimit (0.0f, 1.0f, (float) ((values.momentary + 60.0) / 60.0));
    g.setColour (values.momentary > target + 3.0 ? meterHigh : values.momentary > target - 3.0 ? meterMid : accent);
    g.fillRoundedRectangle (bar.withWidth (juce::jmax (0.0f, bar.getWidth() * f)), 3.0f);
    const float tx = bar.getX() + bar.getWidth() * (float) ((target + 60.0) / 60.0);
    g.setColour (text);
    g.fillRect (tx - 0.5f, bar.getY() - 2.0f, 1.5f, bar.getHeight() + 4.0f);
    r.removeFromTop (6.0f);

    struct Row { const char* key; juce::String value; const char* unit; };
    const Row rows[] = {
        { "gui.momentary", formatValue (values.momentary), "LUFS" },
        { "gui.shortTerm", formatValue (values.shortTerm), "LUFS" },
        { "gui.integrated", formatValue (values.integrated), "LUFS" },
        { "gui.range", juce::String (values.range, 1), "LU" },
        { "gui.truePeak", formatValue (values.truePeakDb), "dBTP" },
    };
    const float rowH = 17.0f;
    for (const auto& row : rows)
    {
        auto line = r.removeFromTop (rowH);
        g.setFont (juce::Font (11.0f));
        g.setColour (textDim);
        g.drawText (tr (row.key), line.removeFromLeft (line.getWidth() * 0.5f), juce::Justification::centredLeft, false);
        g.setColour (text);
        g.setFont (juce::Font (13.0f, juce::Font::bold));
        g.drawText (row.value, line.removeFromLeft (line.getWidth() * 0.6f), juce::Justification::centredRight, false);
        g.setFont (juce::Font (10.0f));
        g.setColour (textDim);
        g.drawText (row.unit, line.withTrimmedLeft (4.0f), juce::Justification::centredLeft, false);
    }
}
} // namespace ofx::gui
