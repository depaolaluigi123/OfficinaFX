#include "SpectrumAnalyzerStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::spectrumanalyzer
{
namespace
{
    using ofx::StringEntry;
    const StringEntry kStrings[] = {
        { "tab.spectrum", "Spectrum", "Spettro" },
        { "tab.position", "Stereo field", "Campo stereo" },
        { "tab.meters", "Meters", "Misuratori" },
        { "panel.display", "Display", "Visualizzazione" },
        { "panel.position", "Stereo position by band", "Posizione stereo per banda" },
        { "panel.gonio", "Goniometer", "Goniometro" },
        { "panel.levels", "Levels", "Livelli" },
        { "c.bands", "Bands", "Bande" },
        { "c.detector", "Detector", "Rivelatore" },
        { "c.weighting", "Weighting", "Pesatura" },
        { "c.source", "Source", "Sorgente" },
        { "c.response", "Response", "Risposta" },
        { "c.resolution", "Resolution", "Risoluzione" },
        { "t.hold", "Max hold", "Max hold" },
        { "t.freeze", "Freeze", "Blocca" },
        { "b.clear", "Clear hold", "Azzera hold" },
        { "m.peak", "PEAK", "PICCO" },
        { "m.rms", "RMS", "RMS" },
        { "m.tp", "TRUE PK", "PICCO R." },
        { "t.peak", "Peak", "Picco" },
        { "t.rms", "RMS", "RMS" },
        { "t.balance", "Balance", "Bilanciamento" },
        { "t.left", "L", "S" },
        { "t.right", "R", "D" },
        { "t.hint", "Left", "Sinistra" },
        { "t.hintR", "Right", "Destra" },
        { "t.center", "Centre", "Centro" },
        { "choice.Spectrum", "Spectrum", "Spettro" },
        { "choice.Stereo field", "Stereo field", "Campo stereo" },
        { "choice.Meters", "Meters", "Misuratori" },
        { "choice.FFT line", "FFT line", "Linea FFT" },
        { "choice.1/1 oct", "1/1 oct", "1/1 ott" },
        { "choice.1/3 oct", "1/3 oct", "1/3 ott" },
        { "choice.1/6 oct", "1/6 oct", "1/6 ott" },
        { "choice.RMS", "RMS", "RMS" },
        { "choice.Flat", "Flat", "Lineare" },
        { "choice.A", "A", "A" },
        { "choice.C", "C", "C" },
        { "choice.Pink tilt", "Pink tilt", "Inclin. rosa" },
        { "choice.Slow", "Slow", "Lenta" },
        { "choice.Fast", "Fast", "Veloce" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::spectrumanalyzer
