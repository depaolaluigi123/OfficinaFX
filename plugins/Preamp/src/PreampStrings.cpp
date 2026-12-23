#include "PreampStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::preamp
{
namespace
{
    using ofx::StringEntry;
    const StringEntry kStrings[] = {
        { "p.input", "Input", "Ingresso" },
        { "p.character", "Character", "Carattere" },
        { "p.output", "Output", "Uscita" },
        { "k.input", "Input", "Ingresso" },
        { "k.output", "Output", "Uscita" },
        { "k.color", "Color", "Colore" },
        { "k.highPass", "High-pass", "Passa-alto" },
        { "k.drift", "Drift", "Variazione" },
        { "k.quality", "Quality", "Qualit\xc3\xa0" },
        { "t.match", "Match", "Pareggia" },
        { "m.in", "IN", "IN" },
        { "m.out", "OUT", "OUT" },
        { "choice.British", "British", "Britannico" },
        { "choice.Tape", "Tape", "Nastro" },
        { "choice.American", "American", "Americano" },
        { "choice.Clipper", "Clipper", "Clipper" },
        { "choice.German", "German", "Tedesco" },
        { "choice.1x", "1x", "1x" },
        { "choice.2x", "2x", "2x" },
        { "choice.4x", "4x", "4x" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::preamp
