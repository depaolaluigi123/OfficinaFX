#include "FETCompressorStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::fetcompressor
{
namespace
{
    using ofx::StringEntry;

    const StringEntry kStrings[] = {
        { "panel.meter", "Level", "Livello" },
        { "panel.comp", "Compressor", "Compressore" },
        { "panel.color", "Colour", "Colore" },
        { "c.ratio", "Ratio", "Rapporto" },
        { "c.revision", "Colour", "Colore" },
        { "c.meter", "Meter", "Indicatore" },
        { "k.input", "Input", "Ingresso" },
        { "k.output", "Output", "Uscita" },
        { "k.attack", "Attack", "Attacco" },
        { "k.release", "Release", "Rilascio" },
        { "k.analog", "Analog", "Analogico" },
        { "k.mix", "Mix", "Mix" },
        { "t.compoff", "Colour only", "Solo colore" },
        { "m.gr", "GR", "GR" },
        { "m.out", "OUT", "OUT" },
        { "m.in", "IN", "IN" },
        { "choice.4", "4:1", "4:1" },
        { "choice.8", "8:1", "8:1" },
        { "choice.12", "12:1", "12:1" },
        { "choice.20", "20:1", "20:1" },
        { "choice.All", "All", "Tutti" },
        { "choice.Clean", "Clean", "Pulito" },
        { "choice.Dirty", "Dirty", "Sporco" },
        { "choice.GR", "GR", "GR" },
        { "choice.Out", "Out", "Uscita" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::fetcompressor
