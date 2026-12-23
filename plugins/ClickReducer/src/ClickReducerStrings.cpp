#include "ClickReducerStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::clickreducer
{
namespace
{
    using ofx::StringEntry;
    const StringEntry kStrings[] = {
        { "panel.pop", "Pop removal", "Elimina pop" },
        { "panel.click", "Click removal", "Elimina click" },
        { "panel.crackle", "Crackle removal", "Elimina crepitio" },
        { "panel.global", "Detection and repair", "Rilevamento e riparazione" },
        { "panel.levels", "Levels", "Livelli" },
        { "t.on", "Active", "Attivo" },
        { "t.double", "Double pass", "Doppia passata" },
        { "t.dialogue", "Speech", "Parlato" },
        { "t.master", "Master", "Master" },
        { "k.threshold", "Threshold", "Soglia" },
        { "k.sensitivity", "Sensitivity", "Sensibilit\xc3\xa0" },
        { "k.shape", "Shape", "Forma" },
        { "k.reduction", "Crackle", "Crepitio" },
        { "k.voice", "Voice protection", "Protezione voce" },
        { "k.lowFreq", "Low freq", "Freq bassa" },
        { "k.highFreq", "High freq", "Freq alta" },
        { "c.monitor", "Monitor", "Ascolto" },
        { "choice.Output", "Output", "Uscita" },
        { "choice.Removed only", "Removed only", "Solo rimosso" },
        { "g.output", "Output", "Uscita" },
        { "g.removed", "Removed", "Rimosso" },
        { "g.pop", "Pop", "Pop" },
        { "g.click", "Click", "Click" },
        { "g.crackle", "Crackle", "Crepitio" },
        { "g.freeze", "Freeze", "Blocca" },
        { "m.level", "OUT / DEL", "OUT / RIM" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::clickreducer
