#include "FeedbackPresets.h"

#include <ofx/core/Translations.h>

namespace ofx::feedback
{
namespace
{
    const ofx::StringEntry kStrings[] = {
        { "p.howl", "Howl", "Fischio" },
        { "p.time", "Growth", "Crescita" },
        { "p.pitch", "Pitch & vibrato", "Intonazione e vibrato" },
        { "p.direct", "Direct sound", "Suono diretto" },
        { "p.output", "Output", "Uscita" },
        { "k.engine", "Engine", "Motore" },
        { "k.harmonic", "Harmonic", "Armonica" },
        { "k.range", "Instrument", "Strumento" },
        { "k.onset", "Onset", "Inizio" },
        { "k.swell", "Swell", "Crescendo" },
        { "k.decay", "Decay", "Decadimento" },
        { "k.amount", "Amount", "Quantit\xc3\xa0" },
        { "k.sensitivity", "Sensitivity", "Sensibilit\xc3\xa0" },
        { "k.vibRate", "Vib. rate", "Vel. vibrato" },
        { "k.vibDepth", "Vib. depth", "Prof. vibrato" },
        { "k.fbTone", "Howl tone", "Tono fischio" },
        { "k.driveOn", "Drive & tone", "Drive e tono" },
        { "k.drive", "Drive", "Drive" },
        { "k.tone", "Tone", "Tono" },
        { "k.hold", "Hold", "Tieni" },
        { "k.latch", "Latch", "Fisso" },
        { "k.mix", "Mix", "Mix" },
        { "k.output", "Output", "Uscita" },
        { "t.noNote", "waiting for a held note", "in attesa di una nota tenuta" },
        { "t.note", "note", "nota" },
        { "t.howl", "howl", "fischio" },
        { "choice.Tone", "Tone", "Tono" },
        { "choice.String", "String", "Corda" },
        { "choice.Unison", "Unison", "Unisono" },
        { "choice.Octave", "Octave", "Ottava" },
        { "choice.Fifth", "Fifth", "Quinta" },
        { "choice.Two octaves", "Two octaves", "Due ottave" },
        { "choice.Auto", "Auto", "Automatica" },
        { "choice.Guitar", "Guitar", "Chitarra" },
        { "choice.Bass", "Bass", "Basso" },
        { "choice.Wide", "Wide", "Ampio" },
        { "m.in", "IN", "IN" },
        { "m.out", "OUT", "OUT" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::feedback
