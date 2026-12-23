// OfficinaFX - EQ response display with draggable band nodes. GPLv3.
#pragma once

#include <ofx/dsp/Biquad.h>
#include <ofx/dsp/Math.h>
#include <ofx/gui/SpectrumView.h>

#include <functional>
#include <vector>

namespace ofx::gui
{
/** One EQ band as the display understands it (the plugin maps its parameters to/from this). */
struct EqBand
{
    ofx::dsp::BiquadType type = ofx::dsp::BiquadType::Peak;
    float frequency = 1000.0f;
    float gainDb = 0.0f;       ///< used by Peak, LowShelf, HighShelf
    float q = 1.0f;
    int slopeStages = 1;       ///< cascaded 2nd-order sections (cut filters: 1 = 12 dB/oct, 2 = 24 ...)
    bool enabled = true;
    juce::Colour colour = theme::copper;

    bool hasGain() const noexcept
    {
        using T = ofx::dsp::BiquadType;
        return type == T::Peak || type == T::LowShelf || type == T::HighShelf;
    }
};

/** Draws the combined magnitude response of a list of bands over a log-frequency grid (optionally
    on top of a spectrum) and lets the user drag the band nodes: horizontal = frequency, vertical =
    gain, mouse wheel = Q, double click = onBandDoubleClicked (e.g. toggle the band).

    The component never writes to parameters itself. Typical wiring:
      - from the parameters to the view (timer / parameter listener):  view.setBands (bandsFromParams());
      - from the view to the parameters:  view.onBandChanged = [] (int i, const EqBand& b) {...};
      - view.onGesture (i, true/false) around a drag, to call beginChangeGesture()/endChangeGesture(). */
class EqCurveView : public juce::Component
{
public:
    EqCurveView();

    void setSampleRate (double sampleRate);
    void setDbRange (float minDb, float maxDb);
    void setFrequencyRange (double minHz, double maxHz);

    /** Replaces the bands (does not fire callbacks). */
    void setBands (const std::vector<EqBand>& newBands);
    const std::vector<EqBand>& getBands() const noexcept { return bands; }

    void setSelectedBand (int index);
    int getSelectedBand() const noexcept { return selected; }

    /** Spectrum drawn behind the curve (same axes). */
    SpectrumView& getSpectrumView() noexcept { return backdrop; }

    std::function<void (int)> onBandSelected;
    std::function<void (int, const EqBand&)> onBandChanged;
    std::function<void (int)> onBandDoubleClicked;
    std::function<void (int, bool)> onGesture; ///< (band, true = begin / false = end)

    /** Response of a single band in dB at a frequency. */
    static double bandResponseDb (const EqBand& band, double sampleRate, double hz);
    /** Sum of all enabled bands, in dB. */
    double totalResponseDb (double hz) const;

    // mapping and hit testing (component coordinates)
    juce::Point<float> getNodePosition (int bandIndex) const;
    int hitTestBand (juce::Point<float> p, float radius = 10.0f) const;
    /** Moves a band to a pixel position (what a drag does); fires onBandChanged. */
    void dragBandTo (int bandIndex, juce::Point<float> p);

    void resized() override;
    void paintOverChildren (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    SpectrumView backdrop;
    std::vector<EqBand> bands;
    double sampleRate = 44100.0;
    float minDb = -18.0f, maxDb = 18.0f;
    int selected = -1, dragging = -1;
};
} // namespace ofx::gui
