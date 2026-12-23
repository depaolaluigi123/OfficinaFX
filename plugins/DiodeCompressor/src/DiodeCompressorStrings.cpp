#include "DiodeCompressorStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::diodecompressor
{
namespace
{
    using ofx::StringEntry;

    const StringEntry kStrings[] = {
        { "panel.meters", "Reduction", "Riduzione" },
        { "panel.comp", "Compressor", "Compressore" },
        { "panel.limiter", "Limiter", "Limitatore" },
        { "c.deess", "De-Ess", "De-Ess" },
        { "k.input", "Input", "Ingresso" },
        { "k.compress", "Compression", "Compressione" },
        { "k.ratio", "Ratio", "Rapporto" },
        { "k.attack", "Attack", "Attacco" },
        { "k.release", "Release", "Rilascio" },
        { "k.level", "Level", "Livello" },
        { "k.analog", "Analog", "Analogico" },
        { "k.output", "Output", "Uscita" },
        { "k.mix", "Mix", "Mix" },
        { "t.limit", "Limiter on", "Limitatore attivo" },
        { "m.comp", "COMP", "COMP" },
        { "m.limit", "LIMIT", "LIMIT" },
        { "choice.4k", "4 kHz", "4 kHz" },
        { "choice.6k", "6 kHz", "6 kHz" },
        { "choice.8k", "8 kHz", "8 kHz" },
        { "choice.10k", "10 kHz", "10 kHz" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::diodecompressor
