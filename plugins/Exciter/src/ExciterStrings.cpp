#include "ExciterStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::exciter
{
namespace
{
    using ofx::StringEntry;
    const StringEntry kStrings[] = {
        { "panel.classic", "Classic", "Classico" },
        { "panel.global", "Global", "Globale" },
        { "panel.multi", "Multiband (150 / 600 / 2500 / 8000 Hz)", "Multibanda (150 / 600 / 2500 / 8000 Hz)" },
        { "k.tune", "Tune", "Sintonia" },
        { "k.harmonics", "Harmonics", "Armoniche" },
        { "k.mix", "Mix", "Mix" },
        { "k.drive", "Drive", "Drive" },
        { "k.noise", "Noise", "Rumore" },
        { "k.bandDrive1", "Drive 1", "Drive 1" },
        { "k.bandDrive2", "Drive 2", "Drive 2" },
        { "k.bandDrive3", "Drive 3", "Drive 3" },
        { "k.bandDrive4", "Drive 4", "Drive 4" },
        { "k.bandDrive5", "Drive 5", "Drive 5" },
        { "k.bandWidth1", "Width 1", "Ampiezza 1" },
        { "k.bandWidth2", "Width 2", "Ampiezza 2" },
        { "k.bandWidth3", "Width 3", "Ampiezza 3" },
        { "k.bandWidth4", "Width 4", "Ampiezza 4" },
        { "k.bandWidth5", "Width 5", "Ampiezza 5" },
        { "k.punch", "Punch", "Punch" },
        { "k.direct", "Direct", "Diretto" },
        { "k.outGain", "Output", "Uscita" },
        { "c.type", "Type", "Tipo" },
        { "c.mode", "Mode", "Modo" },
        { "m.in", "IN", "IN" },
        { "m.out", "OUT", "OUT" },
        { "choice.Classic", "Classic", "Classico" },
        { "choice.Multiband", "Multiband", "Multibanda" },
        { "choice.A: odd-rich", "A: odd-rich", "A: dispari" },
        { "choice.B: even-rich", "B: even-rich", "B: pari" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::exciter
