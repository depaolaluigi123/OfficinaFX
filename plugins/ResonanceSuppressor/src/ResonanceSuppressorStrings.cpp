#include "ResonanceSuppressorStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::resonancesuppressor
{
namespace
{
    using ofx::StringEntry;
    const StringEntry kStrings[] = {
        { "rs.panel.detect", "Detection", "Rilevamento" },
        { "rs.panel.time", "Timing", "Tempi" },
        { "rs.panel.output", "Stereo and output", "Stereo e uscita" },
        { "rs.depth", "Depth", "Profondit\xc3\xa0" },
        { "rs.sharpness", "Sharpness", "Nitidezza" },
        { "rs.selectivity", "Selectivity", "Selettivit\xc3\xa0" },
        { "rs.notes", "Protect notes", "Proteggi le note" },
        { "rs.attack", "Attack", "Attacco" },
        { "rs.release", "Release", "Rilascio" },
        { "rs.link", "Stereo link", "Collegamento" },
        { "rs.mix", "Mix", "Mix" },
        { "rs.gain", "Output", "Uscita" },
        { "rs.listen", "Listen to", "Ascolta" },
        { "rs.meter.in", "IN", "IN" },
        { "rs.meter.out", "OUT", "OUT" },
        { "rs.curve.level", "Spectrum", "Spettro" },
        { "rs.curve.cut", "Reduction", "Riduzione" },
        { "rs.hint.zone", "Drag the markers: working zone",
          "Trascina gli indicatori: zona di lavoro" },
        { "rs.hint.removed", "Hearing only what is removed", "Ascolti solo ci\xc3\xb2 che viene tolto" },
        { "choice.Result", "Result", "Risultato" },
        { "choice.Removed", "Removed", "Tolto" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::resonancesuppressor
