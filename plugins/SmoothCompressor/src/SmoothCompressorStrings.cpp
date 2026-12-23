#include "SmoothCompressorStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::smoothcompressor
{
namespace
{
    using ofx::StringEntry;

    const StringEntry kStrings[] = {
        { "panel.history", "Gain reduction", "Riduzione di guadagno" },
        { "panel.curve", "Transfer curve", "Curva di trasferimento" },
        { "panel.controls", "Compressor", "Compressore" },
        { "c.character", "Character", "Carattere" },
        { "c.tone", "Tone", "Tono" },
        { "c.sync", "Release sync", "Sync rilascio" },
        { "k.threshold", "Threshold", "Soglia" },
        { "k.ratio", "Ratio", "Rapporto" },
        { "k.attack", "Attack", "Attacco" },
        { "k.release", "Release", "Rilascio" },
        { "k.punch", "Punch", "Punch" },
        { "k.makeup", "Gain", "Guadagno" },
        { "k.analog", "Analog", "Analogico" },
        { "k.mix", "Mix", "Mix" },
        { "k.output", "Output", "Uscita" },
        { "t.autorelease", "Auto release", "Rilascio auto" },
        { "t.automakeup", "Auto gain", "Guadagno auto" },
        { "t.limiter", "Limiter", "Limitatore" },
        { "t.simple", "Simple view", "Vista semplice" },
        { "g.scale", "dB", "dB" },
        { "choice.Electro", "Electro", "Elettronico" },
        { "choice.Opto", "Opto", "Opto" },
        { "choice.Warm", "Warm", "Caldo" },
        { "choice.Smooth", "Smooth", "Morbido" },
        { "choice.1/64", "1/64", "1/64" },
        { "choice.1/32", "1/32", "1/32" },
        { "choice.1/16", "1/16", "1/16" },
        { "choice.1/8", "1/8", "1/8" },
        { "choice.1/4", "1/4", "1/4" },
        { "choice.1/2", "1/2", "1/2" },
        { "choice.1 bar", "1 bar", "1 battuta" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::smoothcompressor
