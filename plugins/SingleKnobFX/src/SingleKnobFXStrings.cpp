#include "SingleKnobFXStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::singleknobfx
{
namespace
{
    using ofx::StringEntry;
    const StringEntry kStrings[] = {
        { "panel.main", "Control", "Controllo" },
        { "c.type", "Type", "Tipo" },
        { "c.rate", "Rate", "Divisione" },
        { "k.knob", "Amount", "Quantit\xc3\xa0" },
        { "k.resonance", "Resonance", "Risonanza" },
        { "k.input", "Input", "Ingresso" },
        { "k.offset", "Offset", "Sfasamento" },
        { "m.out", "OUT", "OUT" },
        { "choice.Bright", "Bright", "Brillante" },
        { "choice.Saturate", "Saturate", "Satura" },
        { "choice.Sweep", "Sweep", "Sweep" },
        { "choice.Loud", "Loud", "Volume" },
        { "choice.Weight", "Weight", "Peso" },
        { "choice.Squeeze", "Squeeze", "Compressione" },
        { "choice.Pump", "Pump", "Pompaggio" },
        { "choice.Space", "Space", "Spazio" },
        { "choice.1/4", "1/4", "1/4" },
        { "choice.1/8", "1/8", "1/8" },
        { "choice.1/2", "1/2", "1/2" },
        { "choice.1 bar", "1 bar", "1 battuta" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::singleknobfx
