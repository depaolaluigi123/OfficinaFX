#include "GraphicEQStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::graphiceq
{
namespace
{
    using ofx::StringEntry;

    const StringEntry kStrings[] = {
        { "graphiceq.link", "Link mode", "Collegamento" },
        { "graphiceq.range", "Range", "Gamma" },
        { "graphiceq.bands", "Bands", "Bande" },
        { "graphiceq.resetFreq", "Default freq.", "Freq. predefinite" },
        { "graphiceq.hint.freq", "Frequency boxes: drag, or right click to type; double click = default",
          "Caselle di frequenza: trascina, o clic destro per scrivere; doppio clic = predefinita" },
        { "graphiceq.qmode", "Q mode", "Modo Q" },
        { "graphiceq.q", "Q (1/3 oct)", "Q (1/3 ott)" },
        { "graphiceq.scale", "Scale", "Scala" },
        { "graphiceq.out", "Output", "Uscita" },
        { "graphiceq.hpf", "High-pass", "Passa-alto" },
        { "graphiceq.lpf", "Low-pass", "Passa-basso" },
        { "graphiceq.flatten", "Flatten", "Azzera" },
        { "graphiceq.setA", "Left / Mid", "Sinistra / Centro" },
        { "graphiceq.setB", "Right / Side", "Destra / Laterale" },
        { "graphiceq.in.meter", "IN", "IN" },
        { "graphiceq.out.meter", "OUT", "OUT" },
        { "graphiceq.hint.linked", "Linked: one set of sliders drives both channels",
          "Collegati: un solo gruppo di cursori governa entrambi i canali" },
        { "graphiceq.hint.lr", "L/R: the two sets drive left and right", "L/R: i due gruppi governano sinistra e destra" },
        { "graphiceq.hint.ms", "M/S: the two sets drive mid and side", "M/S: i due gruppi governano centro e laterale" },
        { "choice.Linked", "Linked", "Collegati" },
        { "choice.L/R", "L/R", "S/D" },
        { "choice.M/S", "M/S", "C/L" },
        { "choice.12 dB", "+/-12 dB", "+/-12 dB" },
        { "choice.18 dB", "+/-18 dB", "+/-18 dB" },
        { "choice.24 dB", "+/-24 dB", "+/-24 dB" },
        { "choice.30 dB", "+/-30 dB", "+/-30 dB" },
        { "choice.36 dB", "+/-36 dB", "+/-36 dB" },
        { "choice.42 dB", "+/-42 dB", "+/-42 dB" },
        { "choice.48 dB", "+/-48 dB", "+/-48 dB" },
        { "choice.4", "4", "4" },
        { "choice.5", "5", "5" },
        { "choice.6", "6", "6" },
        { "choice.7", "7", "7" },
        { "choice.8", "8", "8" },
        { "choice.10", "10", "10" },
        { "choice.12", "12", "12" },
        { "choice.15", "15", "15" },
        { "choice.20", "20", "20" },
        { "choice.24", "24", "24" },
        { "choice.30", "30", "30" },
        { "choice.31", "31", "31" },
        { "choice.Constant Q", "Constant Q", "Q costante" },
        { "choice.Proportional Q", "Proportional Q", "Q proporzionale" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::graphiceq
