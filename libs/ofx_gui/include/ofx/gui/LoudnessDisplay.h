// OfficinaFX - loudness readout (momentary, short-term, integrated, LRA, true peak). GPLv3.
#pragma once

#include <ofx/gui/LanguageAware.h>
#include <ofx/gui/Theme.h>

#include <functional>

namespace ofx::gui
{
/** Numeric loudness panel with a momentary bar and a reset button. Values come from
    ofx::dsp::LoudnessMeter (poll it from the GUI timer):

        display.setValues ({ m.getMomentary(), m.getShortTerm(), m.getIntegrated(),
                             m.getLoudnessRange(), m.getTruePeakDb() });
        display.onReset = [&] { processor.requestLoudnessReset(); };

    The target (default -23 LUFS) draws a marker on the bar; values at or below -120 show "-inf". */
class LoudnessDisplay : public juce::Component, private LanguageAware
{
public:
    struct Values
    {
        double momentary = -120.0, shortTerm = -120.0, integrated = -120.0, range = 0.0, truePeakDb = -120.0;
    };

    explicit LoudnessDisplay (juce::Colour accent = theme::copper);

    void setValues (const Values& v);
    void setTarget (double lufs) { target = lufs; repaint(); }

    std::function<void()> onReset;

    /** "-23.4" / "-inf" formatting used by the display (exposed for tests). */
    static juce::String formatValue (double value, int decimals = 1);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void languageChanged() override;

    juce::Colour accent;
    Values values;
    double target = -23.0;
    juce::TextButton resetButton;
};
} // namespace ofx::gui
