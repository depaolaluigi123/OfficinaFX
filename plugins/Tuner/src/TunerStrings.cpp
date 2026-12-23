#include "TunerStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::tuner
{
namespace
{
    using ofx::StringEntry;
    const StringEntry kStrings[] = {
        { "p.display", "Tuner", "Accordatore" },
        { "p.settings", "Settings", "Impostazioni" },
        { "k.reference", "Reference", "Riferimento" },
        { "k.transpose", "Transpose", "Trasposizione" },
        { "k.tuning", "Tuning", "Accordatura" },
        { "t.mute", "Mute", "Muto" },
        { "m.in", "IN", "IN" },
        { "m.out", "OUT", "OUT" },
        { "tuner.tooLow", "Too low", "Troppo basso" },
        { "tuner.tooHigh", "Too high", "Troppo alto" },
        { "tuner.inTune", "In tune", "Intonato" },
        { "tuner.play", "Play a note", "Suona una nota" },
        { "note.C", "C", "Do" },
        { "note.D", "D", "Re" },
        { "note.E", "E", "Mi" },
        { "note.F", "F", "Fa" },
        { "note.G", "G", "Sol" },
        { "note.A", "A", "La" },
        { "note.B", "B", "Si" },
        { "choice.Chromatic", "Chromatic", "Cromatico" },
        { "choice.Guitar", "Guitar", "Chitarra" },
        { "choice.Guitar Drop D", "Guitar Drop D", "Chitarra Drop D" },
        { "choice.Bass 4", "Bass 4", "Basso 4" },
        { "choice.Bass 5", "Bass 5", "Basso 5" },
        { "choice.Ukulele", "Ukulele", "Ukulele" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::tuner
