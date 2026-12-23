#include "PitchShifterStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::pitchshifter
{
namespace
{
    using ofx::StringEntry;
    const StringEntry kStrings[] = {
        { "panel.mode", "Engine", "Motore" },
        { "panel.shift", "Shift", "Trasposizione" },
        { "panel.output", "Output", "Uscita" },
        { "panel.direct", "Direct", "Diretto" },
        { "panel.v1", "Voice 1", "Voce 1" },
        { "panel.v2", "Voice 2", "Voce 2" },
        { "panel.v3", "Voice 3", "Voce 3" },
        { "panel.v4", "Voice 4", "Voce 4" },
        { "panel.v5", "Voice 5", "Voce 5" },
        { "panel.v6", "Voice 6", "Voce 6" },
        { "c.mode", "Mode", "Modo" },
        { "c.quality", "Quality", "Qualit\xc3\xa0" },
        { "choice.Shift", "Shift", "Trasposizione" },
        { "choice.Harmony", "Harmony", "Armonia" },
        { "choice.Low latency", "Low latency", "Bassa latenza" },
        { "choice.High quality", "High quality", "Alta qualit\xc3\xa0" },
        { "t.formant", "Preserve formant", "Mantieni formante" },
        { "t.direct", "Direct on", "Diretto attivo" },
        { "t.on", "On", "Attiva" },
        { "t.link", "Link", "Unisci" },
        { "k.formantShift", "Formant", "Formante" },
        { "k.semitones", "Semitones", "Semitoni" },
        { "k.cents", "Cents", "Centesimi" },
        { "k.mix", "Mix", "Mix" },
        { "k.level", "Level", "Livello" },
        { "k.pan", "Pan", "Pan" },
        { "k.delay", "Delay", "Ritardo" },
        { "k.pitch", "Pitch", "Altezza" },
        { "k.formant", "Formant", "Formante" },
        { "k.animation", "Animation", "Animazione" },
        { "k.outGain", "Output", "Uscita" },
        { "m.out", "OUT", "OUT" },
        { "iv.up", "up", "su" },
        { "iv.down", "down", "gi\xc3\xb9" },
        { "iv.oct", "oct", "ott" },
        { "iv.0", "Unison", "Unisono" },
        { "iv.1", "Minor 2nd", "Seconda minore" },
        { "iv.2", "Major 2nd", "Seconda maggiore" },
        { "iv.3", "Minor 3rd", "Terza minore" },
        { "iv.4", "Major 3rd", "Terza maggiore" },
        { "iv.5", "Perfect 4th", "Quarta giusta" },
        { "iv.6", "Tritone", "Tritono" },
        { "iv.7", "Perfect 5th", "Quinta giusta" },
        { "iv.8", "Minor 6th", "Sesta minore" },
        { "iv.9", "Major 6th", "Sesta maggiore" },
        { "iv.10", "Minor 7th", "Settima minore" },
        { "iv.11", "Major 7th", "Settima maggiore" },
        { "iv.12", "Octave", "Ottava" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::pitchshifter
