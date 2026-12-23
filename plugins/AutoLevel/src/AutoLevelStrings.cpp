#include "AutoLevelStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::autolevel
{
namespace
{
    using ofx::StringEntry;
    const StringEntry kStrings[] = {
        { "panel.target", "Target and range", "Obiettivo e intervallo" },
        { "panel.detect", "Detector", "Rivelatore" },
        { "panel.out", "Output", "Uscita" },
        { "k.target", "Target", "Obiettivo" },
        { "k.rangeMin", "Max cut", "Taglio max" },
        { "k.rangeMax", "Max boost", "Aumento max" },
        { "k.sensitivity", "Sensitivity", "Sensibilit\xc3\xa0" },
        { "k.musicSensitivity", "Music sens.", "Sens. musica" },
        { "k.outGain", "Output", "Uscita" },
        { "c.speed", "Speed", "Velocit\xc3\xa0" },
        { "c.mode", "Mode", "Modo" },
        { "t.write", "Write fader", "Scrivi fader" },
        { "choice.Slow", "Slow", "Lenta" },
        { "choice.Medium", "Medium", "Media" },
        { "choice.Fast", "Fast", "Veloce" },
        { "choice.Vocal", "Vocal", "Voce" },
        { "choice.Bass", "Bass", "Basso" },
        { "m.out", "OUT", "OUT" },
        { "m.fader", "Control fader", "Fader di controllo" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::autolevel
