#include "AmpStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::amp
{
namespace
{
    using ofx::StringEntry;
    const StringEntry kStrings[] = {
        { "p.input", "Input", "Ingresso" },
        { "p.gate", "Gate", "Gate" },
        { "p.comp", "Compressor", "Compressore" },
        { "p.wah", "Wah", "Wah" },
        { "p.pedal", "Pedal", "Pedale" },
        { "p.head", "Head", "Testata" },
        { "p.cabinet", "Cabinet", "Cassa" },
        { "p.tuner", "Tuner", "Accordatore" },
        { "k.input", "Input", "Ingresso" },
        { "k.output", "Output", "Uscita" },
        { "k.threshold", "Threshold", "Soglia" },
        { "k.amount", "Amount", "Quantit\xc3\xa0" },
        { "k.wahMode", "Mode", "Modo" },
        { "k.position", "Position", "Posizione" },
        { "k.sens", "Sens.", "Sens." },
        { "k.pedal", "Type", "Tipo" },
        { "k.drive", "Drive", "Drive" },
        { "k.tone", "Tone", "Tono" },
        { "k.level", "Level", "Livello" },
        { "k.gain", "Gain", "Gain" },
        { "k.bass", "Bass", "Bassi" },
        { "k.mid", "Mid", "Medi" },
        { "k.treble", "Treble", "Acuti" },
        { "k.presence", "Presence", "Presenza" },
        { "k.master", "Master", "Master" },
        { "k.sag", "Sag", "Sag" },
        { "k.cabinet", "Cabinet", "Cassa" },
        { "k.micPos", "Mic position", "Pos. mic" },
        { "k.micDist", "Mic distance", "Dist. mic" },
        { "k.quality", "Quality", "Qualit\xc3\xa0" },
        { "t.on", "On", "On" },
        { "t.bright", "Bright", "Bright" },
        { "t.tuner", "Tuner", "Accordatore" },
        { "m.in", "IN", "IN" },
        { "m.out", "OUT", "OUT" },
        { "cab.noFile", "No file: Closed 4x12 is used", "Nessun file: si usa Closed 4x12" },
        { "cab.loading", "Loading the file...", "Caricamento del file..." },
        { "cab.missing", "File not found: Closed 4x12 is used", "File non trovato: si usa Closed 4x12" },
        { "cab.ready", "Impulse response loaded (first 100 ms)", "Risposta all'impulso caricata (primi 100 ms)" },
        { "cab.micHint", "Drag the microphone", "Trascina il microfono" },
        { "tuner.noSignal", "Play a string", "Suona una corda" },
        { "tuner.flat", "flat", "basso" },
        { "tuner.sharp", "sharp", "alto" },
        { "tuner.inTune", "In tune", "Intonato" },
        { "tuner.muted", "Output muted", "Uscita silenziata" },
        { "choice.Pedal", "Pedal", "Pedale" },
        { "choice.Auto", "Auto", "Auto" },
        { "choice.MIDI", "MIDI", "MIDI" },
        { "choice.Boost", "Boost", "Boost" },
        { "choice.Overdrive", "Overdrive", "Overdrive" },
        { "choice.Fuzz", "Fuzz", "Fuzz" },
        { "choice.Clean", "Clean", "Pulito" },
        { "choice.Crunch", "Crunch", "Crunch" },
        { "choice.Lead", "Lead", "Solista" },
        { "choice.Bass", "Bass", "Basso" },
        { "choice.Open 1x12", "Open 1x12", "Aperta 1x12" },
        { "choice.Combo 2x10", "Combo 2x10", "Combo 2x10" },
        { "choice.Closed 4x12", "Closed 4x12", "Chiusa 4x12" },
        { "choice.Bass 4x10", "Bass 4x10", "Basso 4x10" },
        { "choice.File", "File", "File" },
        { "choice.2x", "2x", "2x" },
        { "choice.4x", "4x", "4x" },
        { "choice.8x", "8x", "8x" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::amp
