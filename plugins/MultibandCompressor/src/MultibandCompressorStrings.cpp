#include "MultibandCompressorStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::multibandcompressor
{
namespace
{
    using ofx::StringEntry;

    const StringEntry kStrings[] = {
        { "tab.bands", "Bands", "Bande" },
        { "tab.dynamic", "Dynamic EQ", "EQ dinamico" },
        { "panel.global", "Global", "Globale" },
        { "panel.dyn1", "Dynamic band 1", "Banda dinamica 1" },
        { "panel.dyn2", "Dynamic band 2", "Banda dinamica 2" },
        { "band.title", "Band", "Banda" },
        { "k.bands", "Bands", "Bande" },
        { "k.thr", "Threshold", "Soglia" },
        { "k.range", "Range", "Gamma" },
        { "k.ratio", "Ratio", "Rapporto" },
        { "k.attack", "Attack", "Attacco" },
        { "k.release", "Release", "Rilascio" },
        { "k.gain", "Gain", "Guadagno" },
        { "k.knee", "Knee", "Knee" },
        { "k.lookahead", "Lookahead", "Lookahead" },
        { "k.output", "Output", "Uscita" },
        { "k.mix", "Mix", "Mix" },
        { "k.freq", "Freq", "Freq" },
        { "k.q", "Q", "Q" },
        { "t.on", "On", "Attivo" },
        { "c.xoverMode", "Crossover", "Crossover" },
        { "c.releaseMode", "Release mode", "Modo rilascio" },
        { "c.character", "Character", "Carattere" },
        { "c.scSource", "SC source", "Sorgente SC" },
        { "c.sc", "Detector", "Rilevatore" },
        { "m.in", "IN", "IN" },
        { "m.out", "OUT", "OUT" },
        { "choice.Minimum phase", "Minimum phase", "Fase minima" },
        { "choice.Linear phase", "Linear phase", "Fase lineare" },
        { "choice.Manual", "Manual", "Manuale" },
        { "choice.Auto", "Auto", "Auto" },
        { "choice.Clean", "Clean", "Pulito" },
        { "choice.Smooth", "Smooth", "Morbido" },
        { "choice.Internal", "Internal", "Interno" },
        { "choice.External", "External", "Esterno" },
        { "choice.Wide", "Wide", "Larga" },
        { "choice.Band", "Band", "Banda" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::multibandcompressor
