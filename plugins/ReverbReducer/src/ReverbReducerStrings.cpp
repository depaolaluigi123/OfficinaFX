#include "ReverbReducerStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::reverbreducer
{
namespace
{
    using ofx::StringEntry;
    const StringEntry kStrings[] = {
        { "panel.low", "Low band", "Banda bassa" },
        { "panel.mid", "Mid band", "Banda media" },
        { "panel.high", "High band", "Banda alta" },
        { "panel.model", "Reverb model", "Modello del riverbero" },
        { "panel.out", "Output", "Uscita" },
        { "k.reduce", "Reduce", "Riduci" },
        { "k.enhance", "Enhance", "Enfatizza" },
        { "k.gain", "Gain", "Guadagno" },
        { "k.xoLM", "Low/Mid", "Basse/Medie" },
        { "k.xoMH", "Mid/High", "Medie/Alte" },
        { "k.time", "Time", "Tempo" },
        { "k.smoothing", "Smoothing", "Smussamento" },
        { "k.out", "Output", "Uscita" },
        { "t.auto", "Auto time", "Tempo auto" },
        { "c.listen", "Listen", "Ascolto" },
        { "choice.Output", "Output", "Uscita" },
        { "choice.Reverb only", "Reverb only", "Solo riverbero" },
        { "choice.Direct only", "Direct only", "Solo diretto" },
        { "m.out", "OUT", "USC" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::reverbreducer
