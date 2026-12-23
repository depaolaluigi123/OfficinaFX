#include "ADTSimStrings.h"

#include "ADTSimCommon.h"

namespace ofx::adtsim
{
namespace
{
    const StringEntry kStrings[] = {
        // panels
        { "panel.main", "Doubling", "Raddoppio" },
        { "panel.voice1", "Voice 1", "Voce 1" },
        { "panel.voice2", "Voice 2", "Voce 2" },
        { "panel.voice3", "Voice 3", "Voce 3" },
        { "panel.voice4", "Voice 4", "Voce 4" },
        { "panel.direct", "Direct and tone", "Diretto e tono" },
        { "panel.adt", "Tape double", "Raddoppio a nastro" },
        { "panel.source", "Original path", "Percorso originale" },
        { "panel.copy", "Copy path", "Percorso copia" },

        // knobs
        { "k.gain", "Gain", "Guad." },
        { "k.pan", "Pan", "Pan" },
        { "k.delay", "Delay", "Ritardo" },
        { "k.detune", "Detune", "Intonaz." },
        { "k.depth", "Depth", "Prof." },
        { "k.rate", "Rate", "Vel." },
        { "k.feedback", "Feedback", "Feedback" },
        { "k.eqLow", "Low shelf", "Shelf bassi" },
        { "k.eqHigh", "High shelf", "Shelf alti" },
        { "k.output", "Output", "Uscita" },
        { "k.adtTime", "Copy delay", "Ritardo copia" },
        { "k.varispeed", "Speed offset", "Variazione velocit\xc3\xa0" },
        { "k.lfoRate", "LFO rate", "Vel. LFO" },
        { "k.lfoRange", "LFO excursion", "Escursione LFO" },
        { "k.flutter", "Flutter", "Flutter" },
        { "k.flutterRate", "Flutter rate", "Vel. flutter" },
        { "k.drive", "Drive", "Drive" },
        { "k.level", "Level", "Livello" },

        // toggles
        { "t.on", "On", "On" },
        { "t.mute", "Mute", "Muto" },
        { "t.phase", "Phase", "Fase" },
        { "t.direct", "Direct", "Diretto" },
        { "t.align", "Align direct", "Allinea diretto" },
        { "t.lfoOn", "LFO", "LFO" },

        // choice captions
        { "c.mode", "Mode", "Modo" },
        { "c.octave", "Octave", "Ottava" },
        { "c.position", "Copy position", "Posizione copia" },
        { "c.lfoSync", "LFO sync", "Sync LFO" },
        { "c.lfoShape", "LFO shape", "Forma LFO" },

        // choice items
        { "choice.Voices", "Voices", "Voci" },
        { "choice.Tape double", "Tape double", "Raddoppio a nastro" },
        { "choice.-1 oct", "-1 oct", "-1 ott" },
        { "choice.0 oct", "0 oct", "0 ott" },
        { "choice.+1 oct", "+1 oct", "+1 ott" },
        { "choice.Behind", "Behind", "Dietro" },
        { "choice.In front", "In front", "Davanti" },

        // meters
        { "m.in", "IN", "IN" },
        { "m.out", "OUT", "OUT" },
    };
} // namespace

void registerStrings()
{
    core::Translations::get().registerStrings (kStrings, std::size (kStrings));
    util::registerSyncStrings();
}
} // namespace ofx::adtsim