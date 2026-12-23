#include "ClippingRepairStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::clippingrepair
{
namespace
{
    using ofx::StringEntry;
    const StringEntry kStrings[] = {
        { "dc.p.detection", "DETECTION", "RILEVAMENTO" },
        { "dc.p.repair", "REPAIR", "RIPARAZIONE" },
        { "dc.p.output", "OUTPUT", "USCITA" },
        { "dc.p.levels", "Levels", "Livelli" },
        { "dc.find", "Find", "Trova" },
        { "dc.k.threshold", "Threshold", "Soglia" },
        { "dc.k.strength", "Strength", "Forza" },
        { "dc.k.gain", "Gain", "Guadagno" },
        { "dc.c.quality", "Quality", "Qualit\xc3\xa0" },
        { "dc.c.monitor", "Monitor", "Ascolta" },
        { "choice.Fast", "Fast", "Veloce" },
        { "choice.Normal", "Normal", "Normale" },
        { "choice.High", "High", "Alta" },
        { "choice.Result", "Result", "Risultato" },
        { "choice.Added only", "Added only", "Solo aggiunto" },
        { "dc.info.idle", "Play the damaged part, then press Find", "Fai suonare la parte rovinata, poi premi Trova" },
        { "dc.info.found", "Clipping found at {} dB", "Clipping trovato a {} dB" },
        { "dc.info.none", "No clipping found in what was played", "Nessun clipping trovato in ci\xc3\xb2 che \xc3\xa8 stato suonato" },
        { "dc.info.repaired", "Repaired: {} % of samples", "Riparato: {} % dei campioni" },
        { "dc.info.peak", "peak +{} dB", "picco +{} dB" },
        { "m.in", "IN", "IN" },
        { "m.out", "OUT", "OUT" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::clippingrepair
