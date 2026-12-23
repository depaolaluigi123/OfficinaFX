#include "BreathReducerStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::breathreducer
{
namespace
{
    using ofx::StringEntry;
    const StringEntry kStrings[] = {
        { "panel.detect", "Detection", "Rilevamento" },
        { "panel.reduce", "Reduction", "Riduzione" },
        { "panel.room", "Room tone", "Tono ambiente" },
        { "panel.monitor", "Monitor", "Ascolto" },
        { "panel.level", "Out", "Usc." },
        { "k.energy", "Voice level", "Livello voce" },
        { "k.breath", "Breath", "Respiro" },
        { "k.reduction", "Reduction", "Riduzione" },
        { "k.fadeIn", "Fade in", "Entrata" },
        { "k.fadeOut", "Fade out", "Uscita" },
        { "k.room", "Fill", "Riempi" },
        { "c.monitor", "Listen to", "Ascolta" },
        { "choice.Output", "Output", "Uscita" },
        { "choice.Breaths only", "Breaths only", "Solo respiri" },
        { "choice.Voice only", "Voice only", "Solo voce" },
        { "m.out", "OUT", "OUT" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::breathreducer
