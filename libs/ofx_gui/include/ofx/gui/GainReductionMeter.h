// OfficinaFX - single gain-reduction meter, horizontal or vertical. GPLv3.
#pragma once

#include <ofx/gui/LanguageAware.h>
#include <ofx/gui/Theme.h>

namespace ofx::gui
{
/** Shows how many dB of gain reduction are being applied (a positive number). The bar grows
    from the right edge to the left (horizontal) or from the top downwards (vertical), like the
    meters of the dynamics plugins. Rises instantly, falls smoothly, with a short peak-hold tick.
    Call setReduction() from the GUI timer. */
class GainReductionMeter : public juce::Component, private LanguageAware
{
public:
    enum class Orientation { Horizontal, Vertical };

    GainReductionMeter (Orientation o, juce::Colour colour = theme::copper, const juce::String& captionKey = {});

    void setRangeDb (float maxReductionDb);
    void setReduction (float db);
    float getDisplayedDb() const noexcept { return shown; }

    /** Fraction (0..1) of the bar filled by `db` for the given range (exposed for tests). */
    static float fraction (float db, float rangeDb) noexcept;

    void paint (juce::Graphics&) override;

private:
    void languageChanged() override { repaint(); }

    Orientation orientation;
    juce::Colour colour;
    juce::String captionKey;
    float range = 24.0f, shown = 0.0f, peak = 0.0f;
    int holdCounter = 0;
};
} // namespace ofx::gui
