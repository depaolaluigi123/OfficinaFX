#include "TubeCompStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::tubecomp
{
namespace
{
    using ofx::StringEntry;

    const StringEntry kStrings[] = {
        { "panel.ch1", "Channel 1 / Left / Mid", "Canale 1 / Sinistro / Centro" },
        { "panel.ch2", "Channel 2 / Right / Side", "Canale 2 / Destro / Laterale" },
        { "panel.tubes", "Tubes", "Valvole" },
        { "panel.global", "Link and colour", "Collegamento e colore" },
        { "c.link", "Link", "Collegamento" },
        { "c.character", "Character", "Carattere" },
        { "k.input", "Input", "Ingresso" },
        { "k.threshold", "Threshold", "Soglia" },
        { "k.time", "Time constant", "Costante tempo" },
        { "k.output", "Output", "Uscita" },
        { "k.drive", "Drive", "Drive" },
        { "k.mix", "Mix", "Mix" },
        { "m.in", "IN", "IN" },
        { "m.out", "OUT", "OUT" },
        { "m.gr1", "GR 1", "GR 1" },
        { "m.gr2", "GR 2", "GR 2" },
        { "choice.Left/Right", "Left/Right", "Sinistra/Destra" },
        { "choice.Linked", "Linked", "Collegati" },
        { "choice.Mid/Side", "Mid/Side", "Mid/Side" },
        { "choice.Clean", "Clean", "Pulito" },
        { "choice.Glue", "Glue", "Colla" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::tubecomp
