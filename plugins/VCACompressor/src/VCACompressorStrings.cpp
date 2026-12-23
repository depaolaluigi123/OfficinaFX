#include "VCACompressorStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::vcacompressor
{
namespace
{
    using ofx::StringEntry;

    const StringEntry kStrings[] = {
        { "panel.detector", "Detector", "Rilevatore" },
        { "panel.dynamics", "Dynamics", "Dinamica" },
        { "panel.output", "Output", "Uscita" },
        { "panel.meter", "Gain reduction", "Riduzione di guadagno" },
        { "c.model", "Model", "Modello" },
        { "c.knee", "Knee", "Knee" },
        { "c.topology", "Detector", "Rilevatore" },
        { "c.hpf", "Sidechain HPF", "HPF sidechain" },
        { "c.link", "Link", "Collegamento" },
        { "k.threshold", "Threshold", "Soglia" },
        { "k.ratio", "Ratio", "Rapporto" },
        { "k.attack", "Attack", "Attacco" },
        { "k.release", "Release", "Rilascio" },
        { "k.makeup", "Makeup", "Makeup" },
        { "k.mix", "Mix", "Mix" },
        { "k.analog", "Analog", "Analogico" },
        { "k.output", "Output", "Uscita" },
        { "t.auto", "Auto", "Auto" },
        { "t.automakeup", "Auto makeup", "Makeup auto" },
        { "t.scTilt", "Sidechain tilt", "Inclinazione sidechain" },
        { "m.in", "IN", "IN" },
        { "m.out", "OUT", "OUT" },
        { "m.gr", "GR dB", "GR dB" },
        { "choice.Stepped", "Stepped", "A scatti" },
        { "choice.Peak", "Peak", "Picco" },
        { "choice.RMS", "RMS", "RMS" },
        { "choice.Hard", "Hard", "Netto" },
        { "choice.Medium", "Medium", "Medio" },
        { "choice.Soft", "Soft", "Morbido" },
        { "choice.Feed-forward", "Feed-forward", "Feed-forward" },
        { "choice.Feedback", "Feedback", "Feedback" },
        { "choice.60 Hz", "60 Hz", "60 Hz" },
        { "choice.90 Hz", "90 Hz", "90 Hz" },
        { "choice.150 Hz", "150 Hz", "150 Hz" },
        { "choice.Dual", "Dual", "Doppio" },
        { "choice.M/S", "M/S", "M/S" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::vcacompressor
