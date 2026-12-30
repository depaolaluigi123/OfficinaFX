#include "AudioToMidiStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::a2m
{
namespace
{
    using ofx::StringEntry;
    const StringEntry kStrings[] = {
        { "a2m.p.source", "Source", "Sorgente" },
        { "a2m.p.detection", "Detection", "Riconoscimento" },
        { "a2m.p.velocity", "Velocity", "Dinamica" },
        { "a2m.p.output", "MIDI output", "Uscita MIDI" },
        { "a2m.p.take", "Last take", "Ultima registrazione" },
        { "a2m.rangeLow", "Lowest note", "Nota più bassa" },
        { "a2m.rangeHigh", "Highest note", "Nota più alta" },
        { "a2m.response", "Response", "Risposta" },
        { "a2m.midiTiming", "MIDI timing", "Tempi MIDI" },
        { "a2m.sensitivity", "Sensitivity", "Sensibilità" },
        { "a2m.gate", "Noise gate", "Soglia rumore" },
        { "a2m.minLength", "Min length", "Durata min" },
        { "a2m.retrigger", "Retrigger", "Ripennata" },
        { "a2m.maxNotes", "Max notes", "Note max" },
        { "a2m.release", "Release", "Rilascio" },
        { "a2m.velocityMode", "Velocity", "Dinamica" },
        { "a2m.fixedVelocity", "Fixed value", "Valore fisso" },
        { "a2m.velocityCurve", "Curve", "Curva" },
        { "a2m.dynamics", "Dynamics", "Escursione" },
        { "a2m.octave", "Octave", "Ottava" },
        { "a2m.semitone", "Semitones", "Semitoni" },
        { "a2m.channel", "Channel", "Canale" },
        { "a2m.bend", "Pitch bend", "Pitch bend" },
        { "a2m.bendRange", "Bend range", "Estensione" },
        { "a2m.quantise", "Quantise", "Quantizza" },
        { "a2m.strength", "Strength", "Intensità" },
        { "a2m.tuning", "Tuning A4", "Accordatura La4" },
        { "a2m.heard", "Heard: {0} Hz", "Rilevata: {0} Hz" },
        { "a2m.audio", "Audio", "Audio" },
        { "a2m.clear", "Clear", "Cancella" },
        { "a2m.drag", "Drag MIDI", "Trascina MIDI" },
        { "a2m.save", "Save MIDI...", "Salva MIDI..." },
        { "a2m.saveTitle", "Save the last take", "Salva l'ultima registrazione" },
        { "a2m.saveFailed", "The file could not be written", "Impossibile scrivere il file" },
        { "a2m.gateLabel", "GATE", "SOGLIA" },
        { "a2m.play", "Play something", "Suona qualcosa" },
        { "a2m.perVoiceNote", "Pitch bend with chords needs one channel per voice", "Con gli accordi il pitch bend richiede un canale per voce" },
        { "a2m.in", "IN", "IN" },
        { "choice.Mono", "Mono", "Mono" },
        { "choice.Poly", "Poly", "Poly" },
        { "choice.Guitar", "Guitar", "Chitarra" },
        { "choice.Bass", "Bass", "Basso" },
        { "choice.Live", "Live", "Dal vivo" },
        { "choice.Studio", "Studio", "Studio" },
        { "choice.Auto", "Auto", "Auto" },
        { "choice.Standard", "Standard", "Standard" },
        { "choice.Early", "Early", "Anticipati" },
        { "choice.Dynamic", "Dynamic", "Dinamica" },
        { "choice.Fixed", "Fixed", "Fissa" },
        { "choice.Per voice", "One per string voice", "Uno per voce" },
        { "choice.1", "1", "1" }, { "choice.2", "2", "2" }, { "choice.3", "3", "3" }, { "choice.4", "4", "4" },
        { "choice.5", "5", "5" }, { "choice.6", "6", "6" }, { "choice.7", "7", "7" }, { "choice.8", "8", "8" },
        { "choice.9", "9", "9" }, { "choice.10", "10", "10" }, { "choice.11", "11", "11" }, { "choice.12", "12", "12" },
        { "choice.13", "13", "13" }, { "choice.14", "14", "14" }, { "choice.15", "15", "15" }, { "choice.16", "16", "16" },
        { "choice.1/4", "1/4", "1/4" }, { "choice.1/4T", "1/4T", "1/4T" }, { "choice.1/8", "1/8", "1/8" },
        { "choice.1/8T", "1/8T", "1/8T" }, { "choice.1/16", "1/16", "1/16" }, { "choice.1/16T", "1/16T", "1/16T" },
        { "choice.1/32", "1/32", "1/32" },
        { "choice.Pass", "Pass", "Passa" },
        { "choice.Mute", "Mute", "Muto" },
        { "a2m.note.0", "C", "Do" }, { "a2m.note.1", "C#", "Do#" }, { "a2m.note.2", "D", "Re" }, { "a2m.note.3", "D#", "Re#" },
        { "a2m.note.4", "E", "Mi" }, { "a2m.note.5", "F", "Fa" }, { "a2m.note.6", "F#", "Fa#" }, { "a2m.note.7", "G", "Sol" },
        { "a2m.note.8", "G#", "Sol#" }, { "a2m.note.9", "A", "La" }, { "a2m.note.10", "A#", "La#" }, { "a2m.note.11", "B", "Si" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::a2m
