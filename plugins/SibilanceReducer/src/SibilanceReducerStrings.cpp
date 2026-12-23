#include "SibilanceReducerStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::sibilancereducer
{
namespace
{
    using ofx::StringEntry;

    const StringEntry kStrings[] = {
        { "panel.detection", "Detection", "Rilevamento" },
        { "panel.suppression", "Suppression", "Soppressione" },
        { "panel.dynamics", "Dynamics", "Dinamica" },
        { "panel.output", "Output", "Uscita" },
        { "panel.meters", "Levels", "Livelli" },
        { "k.detLow", "Det Low", "Rilev. basso" },
        { "k.detHigh", "Det High", "Rilev. alto" },
        { "k.suppLow", "Sup Low", "Sopp. basso" },
        { "k.suppHigh", "Sup High", "Sopp. alto" },
        { "k.threshold", "Threshold", "Soglia" },
        { "k.ratio", "Ratio", "Rapporto" },
        { "k.range", "Range", "Gamma" },
        { "k.attack", "Attack", "Attacco" },
        { "k.release", "Release", "Rilascio" },
        { "k.lookahead", "Lookahead", "Lookahead" },
        { "k.mix", "Mix", "Mix" },
        { "k.output", "Output", "Uscita" },
        { "t.link", "Link", "Collega" },
        { "t.auto", "Auto threshold", "Soglia auto" },
        { "c.mode", "Mode", "Modo" },
        { "c.shape", "Filter", "Filtro" },
        { "c.listen", "Listen", "Ascolto" },
        { "m.in", "IN", "IN" },
        { "m.out", "OUT", "OUT" },
        { "m.gr", "GR", "GR" },
        { "graph.detect", "Detect", "Rilevamento" },
        { "graph.suppress", "Suppress", "Soppressione" },
        { "choice.Split", "Split", "Diviso" },
        { "choice.Wide", "Wide", "Banda larga" },
        { "choice.Band", "Band", "Banda" },
        { "choice.High-shelf", "High-shelf", "Shelf alto" },
        { "choice.Detector", "Detector", "Rilevatore" },
        { "choice.Removed signal", "Removed signal", "Segnale rimosso" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::sibilancereducer
