#include "NeuralAmpStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::neuralAmp
{
namespace
{
    const ofx::StringEntry kStrings[] = {
        { "f.namModel", "Amp / pedal (.nam)", "Ampli / pedale (.nam)" },
        { "f.cabIr", "Cabinet IR (optional)", "IR della cassa (facoltativa)" },
        { "p.gate", "Noise gate", "Noise gate" },
        { "p.amp", "Amp", "Ampli" },
        { "p.eq", "Equalizer", "Equalizzatore" },
        { "p.comp", "Compressor", "Compressore" },
        { "p.reverb", "Reverb", "Riverbero" },
        { "k.threshold", "Threshold", "Soglia" },
        { "k.gain", "Gain", "Gain" },
        { "k.level", "Level", "Livello" },
        { "k.bass", "Bass", "Bassi" },
        { "k.mid", "Mid", "Medi" },
        { "k.treble", "Treble", "Alti" },
        { "k.reverb", "Amount", "Quantit\xc3\xa0" },
        { "k.reverbType", "Type", "Tipo" },
        { "t.on", "On", "Acceso" },
        { "m.in", "In", "Ing." },
        { "m.out", "Out", "Usc." },
        { "choice.Spring", "Spring", "Molle" },
        { "choice.Room", "Room", "Stanza" },
        { "choice.Plate", "Plate", "Piastra" },
        { "choice.Hall", "Hall", "Sala" },
    };
}

void registerStrings() { ofx::core::Translations::get().registerStrings (kStrings); }
} // namespace ofx::neuralAmp
