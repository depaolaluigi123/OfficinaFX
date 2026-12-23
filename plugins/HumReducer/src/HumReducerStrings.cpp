#include "HumReducerStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::humreducer
{
namespace
{
    using ofx::StringEntry;
    const StringEntry kStrings[] = {
        { "panel.comb", "Hum comb", "Pettine del ronzio" },
        { "panel.depth", "Notch depth per harmonic", "Profondit\xc3\xa0 per armonica" },
        { "panel.hpf", "High-pass", "Passa-alto" },
        { "panel.level", "Level", "Livello" },
        { "k.frequency", "Frequency", "Frequenza" },
        { "k.harmonics", "Harmonics", "Armoniche" },
        { "k.q", "Q", "Q" },
        { "k.sensitivity", "Sensitivity", "Sensibilit\xc3\xa0" },
        { "k.slope", "Slope", "Pendenza" },
        { "k.hpfFreq", "Cutoff", "Taglio" },
        { "k.inGain", "In", "Ingr." },
        { "k.outGain", "Out", "Usc." },
        { "k.d1", "1", "1" }, { "k.d2", "2", "2" }, { "k.d3", "3", "3" }, { "k.d4", "4", "4" },
        { "k.d5", "5", "5" }, { "k.d6", "6", "6" }, { "k.d7", "7", "7" }, { "k.d8", "8", "8" },
        { "t.auto", "Auto", "Auto" },
        { "t.even", "Even", "Pari" },
        { "t.on", "Active", "Attivo" },
        { "t.tone", "Tone", "Tono" },
        { "t.listen", "Listen", "Ascolto" },
        { "c.filter", "Filter", "Filtro" },
        { "c.slope", "Slope", "Pendenza" },
        { "choice.Notch comb", "Notch comb", "Pettine" },
        { "choice.Adaptive", "Adaptive", "Adattivo" },
        { "choice.12 dB/oct", "12 dB/oct", "12 dB/ott" },
        { "choice.24 dB/oct", "24 dB/oct", "24 dB/ott" },
        { "choice.48 dB/oct", "48 dB/oct", "48 dB/ott" },
        { "m.level", "OUT / DEL", "OUT / RIM" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::humreducer
