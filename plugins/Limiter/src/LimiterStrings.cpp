#include "LimiterStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::limiter
{
namespace
{
    using ofx::StringEntry;

    const StringEntry kStrings[] = {
        { "tab.main", "Main", "Principale" },
        { "tab.bands", "Multiband", "Multibanda" },
        { "panel.levels", "Levels", "Livelli" },
        { "panel.history", "Gain reduction", "Riduzione di guadagno" },
        { "panel.character", "Character", "Carattere" },
        { "panel.dither", "Dither", "Dither" },
        { "panel.crossover", "Crossover", "Crossover" },
        { "k.threshold", "Threshold", "Soglia" },
        { "k.ceiling", "Ceiling", "Tetto" },
        { "k.release", "Release", "Rilascio" },
        { "k.knee", "Knee", "Knee" },
        { "k.enhance", "Enhance", "Enfasi" },
        { "k.bands", "Bands", "Bande" },
        { "k.xover1", "Xover 1", "Cross 1" },
        { "k.xover2", "Xover 2", "Cross 2" },
        { "k.xover3", "Xover 3", "Cross 3" },
        { "k.xover4", "Xover 4", "Cross 4" },
        { "k.gain", "Gain", "Guadagno" },
        { "k.bandRelease", "Release", "Rilascio" },
        { "k.priority", "Priority", "Priorit\xc3\xa0" },
        { "t.link", "Link", "Collega" },
        { "t.truePeak", "True peak", "Picco reale" },
        { "t.autoGain", "Auto gain", "Auto gain" },
        { "c.mode", "Mode", "Modo" },
        { "c.autoRelease", "Auto release", "Rilascio auto" },
        { "c.character", "Character", "Carattere" },
        { "c.bits", "Bits", "Bit" },
        { "c.shape", "Shape", "Forma" },
        { "m.in", "IN", "IN" },
        { "m.out", "OUT", "OUT" },
        { "m.gr", "GR", "GR" },
        { "band.title", "Band", "Banda" },
        { "readout.truePeak", "True peak", "Picco reale" },
        { "choice.Single", "Single", "Singola" },
        { "choice.Multiband", "Multiband", "Multibanda" },
        { "choice.Smooth", "Smooth", "Morbido" },
        { "choice.Fast", "Fast", "Veloce" },
        { "choice.Transparent", "Transparent", "Trasparente" },
        { "choice.Punchy", "Punchy", "Incisivo" },
        { "choice.Warm", "Warm", "Caldo" },
        { "choice.24", "24", "24" },
        { "choice.20", "20", "20" },
        { "choice.16", "16", "16" },
        { "choice.TPDF flat", "TPDF flat", "TPDF piatto" },
        { "choice.Shaped 1", "Shaped 1", "Sagomato 1" },
        { "choice.Shaped 2", "Shaped 2", "Sagomato 2" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::limiter
