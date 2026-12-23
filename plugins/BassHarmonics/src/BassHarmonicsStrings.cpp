#include "BassHarmonicsStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::bassharmonics
{
namespace
{
    using ofx::StringEntry;
    const StringEntry kStrings[] = {
        { "panel.band", "Band", "Banda" },
        { "panel.harm", "Harmonics", "Armoniche" },
        { "panel.sub", "Subharmonic", "Subarmonica" },
        { "panel.opt", "Options", "Opzioni" },
        { "panel.out", "Output", "Uscita" },
        { "k.frequency", "Frequency", "Frequenza" },
        { "k.origBass", "Original", "Originale" },
        { "k.direct", "Direct", "Diretto" },
        { "k.harmonics", "Amount", "Quantità" },
        { "k.harmonicsDecay", "Decay", "Decadimento" },
        { "k.subAmount", "Amount", "Quantità" },
        { "k.subRange", "Range", "Gamma" },
        { "k.subAlign", "Sub delay", "Ritardo sub" },
        { "k.outGain", "Output", "Uscita" },
        { "c.mode", "Mode", "Modo" },
        { "c.response", "Response", "Risposta" },
        { "c.highpass", "High-pass", "Passa-alto" },
        { "c.monitor", "Monitor", "Monitor" },
        { "m.in", "IN", "IN" },
        { "m.out", "OUT", "OUT" },
        { "choice.Harmonics", "Harmonics", "Armoniche" },
        { "choice.Subharmonic", "Subharmonic", "Subarmonica" },
        { "choice.Both", "Both", "Entrambe" },
        { "choice.Tight", "Tight", "Stretta" },
        { "choice.Loose", "Loose", "Larga" },
        { "choice.Harmonics only", "Harmonics only", "Solo armoniche" },
        { "choice.Sub only", "Sub only", "Solo sub" },
        { "choice.20 Hz", "20 Hz", "20 Hz" },
        { "choice.30 Hz", "30 Hz", "30 Hz" },
        { "choice.40 Hz", "40 Hz", "40 Hz" },
        { "choice.50 Hz", "50 Hz", "50 Hz" },
        { "choice.60 Hz", "60 Hz", "60 Hz" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::bassharmonics
