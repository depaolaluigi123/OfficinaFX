#include "PitchCorrectionStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::pitchcorrection
{
namespace
{
    using ofx::StringEntry;
    const StringEntry kStrings[] = {
        { "p.pitch", "Pitch", "Altezza" },
        { "p.scale", "Scale", "Scala" },
        { "p.correction", "Correction", "Correzione" },
        { "c.key", "Key", "Tonalit\xc3\xa0" },
        { "c.scale", "Scale", "Scala" },
        { "c.range", "Range", "Gamma" },
        { "k.speed", "Speed", "Velocit\xc3\xa0" },
        { "k.amount", "Amount", "Quantit\xc3\xa0" },
        { "k.humanize", "Humanize", "Umanizza" },
        { "k.vibrato", "Vibrato", "Vibrato" },
        { "k.transpose", "Transpose", "Trasposiz." },
        { "k.reference", "Reference", "Riferimento" },
        { "k.mix", "Mix", "Mix" },
        { "k.outGain", "Output", "Uscita" },
        { "t.formant", "Formant", "Formante" },
        { "t.midi", "MIDI", "MIDI" },
        { "m.in", "IN", "IN" },
        { "m.out", "OUT", "OUT" },
        { "tune.none", "--", "--" },
        { "tune.detected", "Detected", "Rilevata" },
        { "tune.corrected", "Corrected", "Corretta" },
        { "note.C", "C", "Do" },
        { "note.D", "D", "Re" },
        { "note.E", "E", "Mi" },
        { "note.F", "F", "Fa" },
        { "note.G", "G", "Sol" },
        { "note.A", "A", "La" },
        { "note.B", "B", "Si" },
        { "choice.C", "C", "Do" },
        { "choice.C#", "C#", "Do#" },
        { "choice.D", "D", "Re" },
        { "choice.D#", "D#", "Re#" },
        { "choice.E", "E", "Mi" },
        { "choice.F", "F", "Fa" },
        { "choice.F#", "F#", "Fa#" },
        { "choice.G", "G", "Sol" },
        { "choice.G#", "G#", "Sol#" },
        { "choice.A", "A", "La" },
        { "choice.A#", "A#", "La#" },
        { "choice.B", "B", "Si" },
        { "choice.Chromatic", "Chromatic", "Cromatica" },
        { "choice.Major", "Major", "Maggiore" },
        { "choice.Natural Minor", "Natural Minor", "Minore naturale" },
        { "choice.Harmonic Minor", "Harmonic Minor", "Minore armonica" },
        { "choice.Melodic Minor", "Melodic Minor", "Minore melodica" },
        { "choice.Major Pentatonic", "Major Pentatonic", "Pentatonica magg." },
        { "choice.Minor Pentatonic", "Minor Pentatonic", "Pentatonica min." },
        { "choice.Blues", "Blues", "Blues" },
        { "choice.Custom", "Custom", "Personalizzata" },
        { "choice.Low Voice", "Low Voice", "Voce grave" },
        { "choice.Mid Voice", "Mid Voice", "Voce media" },
        { "choice.High Voice", "High Voice", "Voce acuta" },
        { "choice.Instrument", "Instrument", "Strumento" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::pitchcorrection
