#include "InductorEQStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::inductoreq
{
namespace
{
    using ofx::StringEntry;
    const StringEntry kStrings[] = {
        { "panel.model3", "Three-band", "Tre bande" },
        { "panel.model4", "Four-band", "Quattro bande" },
        { "panel.mastering", "Mastering", "Mastering" },
        { "panel.tube", "Tube shelf", "Shelf a valvole" },
        { "panel.preamp", "Preamp", "Preamplificatore" },
        { "panel.curve", "Response", "Risposta" },
        { "k.hpf", "High-pass", "Passa-alto" },
        { "k.lpf", "Low-pass", "Passa-basso" },
        { "k.freq", "Freq", "Freq" },
        { "k.gain", "Gain", "Guadagno" },
        { "k.lf", "Low", "Bassi" },
        { "k.lmf", "Low-mid", "Medio-bassi" },
        { "k.mf", "Mid", "Medi" },
        { "k.hmf", "High-mid", "Medio-alti" },
        { "k.hf", "High (12k)", "Alti (12k)" },
        { "k.bass", "Bass", "Bassi" },
        { "k.treble", "Treble", "Acuti" },
        { "k.top", "Top", "Estremo alto" },
        { "k.gainA", "Gain L / M", "Guad. S / M" },
        { "k.gainB", "Gain R / S", "Guad. D / S" },
        { "k.boost", "Boost", "Enfasi" },
        { "k.cut", "Cut", "Taglio" },
        { "k.drive", "Drive", "Saturazione" },
        { "k.inGain", "Input", "Ingresso" },
        { "k.outGain", "Output", "Uscita" },
        { "s.hiQ", "High Q", "Q alto" },
        { "s.bell", "Bell", "Campana" },
        { "s.preampOn", "Preamp on", "Preamp attivo" },
        { "s.phase", "Phase invert", "Inverti fase" },
        { "s.noise", "Noise", "Rumore" },
        { "c.model", "Voicing", "Voce" },
        { "choice.Three-band", "Three-band", "Tre bande" },
        { "choice.Four-band", "Four-band", "Quattro bande" },
        { "choice.Mastering", "Mastering", "Mastering" },
        { "choice.Tube Shelf", "Tube Shelf", "Shelf valvole" },
        { "choice.Narrow", "Narrow", "Stretta" },
        { "choice.Medium", "Medium", "Media" },
        { "choice.Wide", "Wide", "Larga" },
        { "choice.Linked", "Linked", "Collegato" },
        { "choice.L/R", "L/R", "S/D" },
        { "choice.M/S", "M/S", "M/S" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::inductoreq
