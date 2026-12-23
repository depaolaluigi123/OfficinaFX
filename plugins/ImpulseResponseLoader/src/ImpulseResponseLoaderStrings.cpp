#include "ImpulseResponseLoaderStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::impulseresponseloader
{
using ofx::StringEntry;
namespace
{
    const StringEntry kStrings[] = {
        { "panel.slotA", "Impulse response A", "Risposta all'impulso A" },
        { "panel.slotB", "Impulse response B", "Risposta all'impulso B" },
        { "panel.ir", "Impulse response shaping", "Modellazione della risposta" },
        { "panel.tone", "Tone", "Tono" },
        { "panel.align", "Alignment and filters", "Allineamento e filtri" },
        { "panel.output", "Input, mix and output", "Ingresso, mix e uscita" },

        { "c.source", "Source", "Sorgente" },
        { "c.irFormat", "IR format", "Formato IR" },
        { "b.generate", "Generate", "Genera" },
        { "t.reverse", "Reverse", "Inverti" },
        { "t.normalize", "Normalize", "Normalizza" },
        { "t.phaseL", "Invert L", "Inverti L" },
        { "t.phaseR", "Invert R", "Inverti R" },

        { "k.crossfade", "A/B", "A/B" },
        { "k.preDelay", "Pre-delay", "Pre-delay" },
        { "k.irStart", "IR start", "Inizio IR" },
        { "k.irLength", "IR length", "Lunghezza IR" },
        { "k.stretch", "Stretch", "Stiramento" },
        { "k.lowFreq", "Low freq", "Freq. bassa" },
        { "k.lowGain", "Low gain", "Guad. basso" },
        { "k.lowQ", "Low Q", "Q basso" },
        { "k.midFreq", "Mid freq", "Freq. media" },
        { "k.midGain", "Mid gain", "Guad. medio" },
        { "k.midQ", "Mid Q", "Q medio" },
        { "k.highFreq", "High freq", "Freq. alta" },
        { "k.highGain", "High gain", "Guad. alto" },
        { "k.highQ", "High Q", "Q alto" },
        { "k.delayL", "Delay L", "Ritardo L" },
        { "k.delayR", "Delay R", "Ritardo R" },
        { "k.lowCut", "Low cut", "Taglio basso" },
        { "k.highCut", "High cut", "Taglio alto" },
        { "k.inGain", "Input", "Ingresso" },
        { "k.dryGain", "Dry", "Dry" },
        { "k.wetGain", "Wet", "Wet" },
        { "k.mix", "Mix", "Mix" },
        { "k.outGain", "Output", "Uscita" },

        { "choice.None", "None", "Nessuna" },
        { "choice.File", "File", "File" },
        { "choice.Small room", "Small room", "Stanza piccola" },
        { "choice.Large hall", "Large hall", "Sala grande" },
        { "choice.Plate", "Plate", "Piastra" },
        { "choice.Cabinet 1x12", "Cabinet 1x12", "Cassa 1x12" },
        { "choice.Cabinet 4x12", "Cabinet 4x12", "Cassa 4x12" },
        { "choice.Cabinet 2x10", "Cabinet 2x10", "Cassa 2x10" },
        { "choice.Auto", "Auto", "Automatico" },
        { "choice.Mono", "Mono", "Mono" },
        { "choice.True stereo", "True stereo", "Vero stereo" },

        { "s.empty", "Empty", "Vuoto" },
        { "s.loading", "Loading...", "Caricamento..." },
        { "s.ok", "Loaded", "Caricato" },
        { "s.missing", "File not found", "File non trovato" },
        { "s.unreadable", "Cannot read file", "File illeggibile" },
        { "m.in", "IN", "IN" },
        { "m.out", "OUT", "OUT" },
    };
} // namespace

void registerStrings()
{
    core::Translations::get().registerStrings (kStrings, std::size (kStrings));
}
} // namespace ofx::impulseresponseloader
