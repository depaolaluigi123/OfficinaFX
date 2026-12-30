#include "SwellPresets.h"

#include "Sync.h"

namespace ofx::swell
{
namespace
{
    const ofx::StringEntry kStrings[] = {
        { "p.envelope", "Envelope over the input", "Inviluppo sopra l'ingresso" },
        { "p.swell", "Swell", "Swell" },
        { "p.trigger", "Trigger", "Innesco" },
        { "p.filter", "Filter", "Filtro" },
        { "p.output", "Output", "Uscita" },
        { "k.attack", "Attack", "Attacco" },
        { "k.sync", "Attack sync", "Sync attacco" },
        { "k.curve", "Curve", "Curva" },
        { "k.depth", "Depth", "Profondit\xc3\xa0" },
        { "k.release", "Release", "Rilascio" },
        { "k.sensitivity", "Sensitivity", "Sensibilit\xc3\xa0" },
        { "k.threshold", "Threshold", "Soglia" },
        { "k.hold", "Hold", "Tenuta" },
        { "k.retrigger", "Retrigger", "Nuovo innesco" },
        { "k.source", "Trigger from", "Innesco da" },
        { "k.lookAhead", "Look ahead", "Anticipo" },
        { "k.filter", "Amount", "Quantit\xc3\xa0" },
        { "k.resonance", "Resonance", "Risonanza" },
        { "k.mix", "Mix", "Mix" },
        { "k.output", "Output", "Uscita" },
        { "choice.Linear", "Linear", "Lineare" },
        { "choice.Exponential", "Exponential", "Esponenziale" },
        { "choice.S shape", "S shape", "A esse" },
        { "choice.Every note", "Every note", "Ogni nota" },
        { "choice.After silence", "After silence", "Dopo il silenzio" },
        { "choice.Input", "Input", "Ingresso" },
        { "choice.Sidechain", "Sidechain", "Sidechain" },
        { "m.in", "IN", "IN" },
        { "m.out", "OUT", "OUT" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
    sync::registerStrings();
}
} // namespace ofx::swell
