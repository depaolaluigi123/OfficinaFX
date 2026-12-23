// OfficinaFX - log-frequency spectrum display (pre / post curves + peak hold). GPLv3.
#pragma once

#include <ofx/gui/GraphScale.h>
#include <ofx/gui/Theme.h>

#include <vector>

namespace ofx::gui
{
/** Draws up to three curves over a log-frequency / dB grid:
      Pre       the input spectrum (filled, dim)
      Post      the output spectrum (filled + line, in the accent colour)
      PeakHold  a thin line
    Feed the curves from the GUI timer with the data of ofx::dsp::SpectrumAnalyser:

        spectrumView.setSpectrum (SpectrumView::Post, analyser.getSpectrumDb().data(),
                                  analyser.getNumBins(), analyser.getSampleRate());

    `numBins` values span 0 Hz .. Nyquist (bin k = k * sampleRate / (2 * (numBins - 1)) Hz). */
class SpectrumView : public juce::Component
{
public:
    enum Layer { Pre = 0, Post, PeakHold, kNumLayers };

    explicit SpectrumView (juce::Colour accent = theme::copper);

    void setDbRange (float minDb, float maxDb);
    void setFrequencyRange (double minHz, double maxHz);
    void setSpectrum (Layer layer, const float* db, int numBins, double sampleRate);
    void clearLayer (Layer layer);

    // coordinate mapping inside the plot area (component coordinates)
    juce::Rectangle<float> getPlotArea() const;
    float frequencyToX (double hz) const;
    double xToFrequency (float x) const;
    float dbToY (float db) const;
    float yToDb (float y) const;

    void paint (juce::Graphics&) override;

    /** Builds the outline of a curve at one value per pixel column (maximum of the bins in that
        column). Exposed for testing. */
    juce::Path buildPath (Layer layer, bool closeToBottom) const;

private:
    struct Data
    {
        std::vector<float> db;
        double sampleRate = 44100.0;
    };

    juce::Colour accent;
    LogScale freqScale;
    LinearScale dbScale { -90.0, 6.0 };
    Data layers[kNumLayers];
};
} // namespace ofx::gui
