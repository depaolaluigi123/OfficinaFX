#include "StringResonatorStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::stringresonator
{
namespace
{
    using ofx::StringEntry;
    const StringEntry kStrings[] = {
        { "p.strings", "Strings", "Corde" },
        { "p.string", "Selected string", "Corda scelta" },
        { "p.tuning", "Tuning", "Intonazione" },
        { "p.sound", "Sound", "Suono" },
        { "p.meters", "Level", "Livello" },
        { "k.note", "Note", "Nota" },
        { "k.level", "Level", "Livello" },
        { "k.pan", "Pan", "Pan" },
        { "k.root", "Root", "Base" },
        { "k.decay", "Decay", "Durata" },
        { "k.brightness", "Brightness", "Brillantezza" },
        { "k.detune", "Detune", "Scordatura" },
        { "k.lowCut", "Low cut", "Taglio bassi" },
        { "k.mix", "Mix", "Mix" },
        { "k.outGain", "Output", "Uscita" },
        { "t.midi", "MIDI", "MIDI" },
        { "c.mode", "Mode", "Modo" },
        { "c.chord", "Chord", "Accordo" },
        { "c.polarity", "Polarity", "Polarit\xc3\xa0" },
        { "m.in", "IN", "IN" },
        { "m.out", "OUT", "OUT" },
        { "choice.Strings", "Strings", "Corde" },
        { "choice.Comb", "Comb", "Pettine" },
        { "choice.Custom", "Custom", "Libero" },
        { "choice.Unison", "Unison", "Unisono" },
        { "choice.Octaves", "Octaves", "Ottave" },
        { "choice.Fifths", "Fifths", "Quinte" },
        { "choice.Major", "Major", "Maggiore" },
        { "choice.Minor", "Minor", "Minore" },
        { "choice.Sus4", "Sus4", "Sus4" },
        { "choice.Major 7", "Major 7", "Maggiore 7" },
        { "choice.Minor 7", "Minor 7", "Minore 7" },
        { "choice.Dominant 7", "Dominant 7", "Dominante 7" },
        { "choice.Positive", "Positive", "Positiva" },
        { "choice.Negative", "Negative", "Negativa" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::stringresonator
