#include "PseudoStereoStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::pseudostereo
{
namespace
{
    using ofx::StringEntry;
    const StringEntry kStrings[] = {
        { "p.synth", "Synthesis", "Sintesi" },
        { "p.output", "Output", "Uscita" },
        { "p.monitor", "Monitor", "Monitor" },
        { "k.spread", "Spread", "Apertura" },
        { "k.density", "Density", "Densit\xc3\xa0" },
        { "k.centerFreq", "Comb start", "Inizio comb" },
        { "k.sweeps", "Comb motion", "Movimento comb" },
        { "k.lfSpread", "Keep lows", "Bassi al centro" },
        { "k.shape", "Shape", "Forma" },
        { "k.tweak", "Comb offset", "Spostamento comb" },
        { "k.delay", "Delay", "Ritardo" },
        { "k.xFeed", "Cross-feed", "Cross-feed" },
        { "k.width", "Width", "Larghezza" },
        { "k.rotation", "Rotation", "Rotazione" },
        { "k.inGain", "Input", "Ingresso" },
        { "t.swapLR", "Swap", "Scambia" },
        { "t.invL", "Inv L", "Inv S" },
        { "t.invR", "Inv R", "Inv D" },
        { "c.mode", "Mode", "Modo" },
        { "choice.Comb", "Comb", "Pettine" },
        { "choice.Band split", "Band split", "Divisione in bande" },
        { "choice.Comb + band split", "Comb + band split", "Pettine + bande" },
        { "m.corr", "L/R correlation", "Correlazione S/D" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::pseudostereo
