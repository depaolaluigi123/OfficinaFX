#include "ParallelHarmonicsStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::parallelharmonics
{
namespace
{
    using ofx::StringEntry;
    const StringEntry kStrings[] = {
        { "panel.edge", "Highs", "Alti" },
        { "panel.body", "Lows", "Bassi" },
        { "panel.global", "Global", "Globale" },
        { "k.freq", "Freq", "Freq" },
        { "k.gain", "Gain", "Guad." },
        { "k.q", "Q", "Q" },
        { "k.send", "Drive", "Drive" },
        { "k.return", "Level", "Livello" },
        { "k.tapeDepth", "Colour depth", "Prof. colore" },
        { "k.mix", "Mix", "Mix" },
        { "k.outGain", "Output", "Uscita" },
        { "c.mode", "Harmonics", "Armoniche" },
        { "c.tapeSpeed", "Colour rate", "Vel. colore" },
        { "t.eqBypass", "Pre-EQ off", "Pre-EQ escluso" },
        { "m.in", "IN", "IN" },
        { "m.out", "OUT", "OUT" },
        { "choice.Even", "Even", "Pari" },
        { "choice.Odd", "Odd", "Dispari" },
        { "choice.Balanced", "Balanced", "Bilanciate" },
        { "choice.Full", "Full", "Piene" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::parallelharmonics
