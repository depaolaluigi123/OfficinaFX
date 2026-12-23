#include "PlosiveReducerStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::plosivereducer
{
namespace
{
    using ofx::StringEntry;
    const StringEntry kStrings[] = {
        { "p.input", "In", "Ingr." },
        { "p.output", "Output", "Uscita" },
        { "p.history", "Low band and reduction", "Banda bassa e riduzione" },
        { "p.control", "Detection and reduction", "Rilevamento e riduzione" },
        { "k.sensitivity", "Sensitivity", "Sensibilit\xc3\xa0" },
        { "k.reduction", "Reduction", "Riduzione" },
        { "k.frequency", "Frequency", "Frequenza" },
        { "k.recovery", "Recovery", "Recupero" },
        { "k.outGain", "Output", "Uscita" },
        { "c.monitor", "Listen to", "Ascolta" },
        { "t.thump", "Thump", "Botto" },
        { "h.low", "Low band", "Banda bassa" },
        { "h.reduction", "Reduction", "Riduzione" },
        { "m.in", "IN", "IN" },
        { "m.out", "OUT", "OUT" },
        { "choice.Result", "Result", "Risultato" },
        { "choice.Removed", "Removed", "Rimosso" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::plosivereducer
