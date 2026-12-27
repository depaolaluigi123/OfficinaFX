#include "SlicerPresets.h"

#include "Sync.h"

namespace ofx::slicer
{
namespace
{
    const ofx::StringEntry kStrings[] = {
        { "p.steps", "Steps", "Passi" },
        { "p.clock", "Clock", "Tempo" },
        { "p.gate", "Gate", "Gate" },
        { "p.lanes", "Pan & filter", "Pan e filtro" },
        { "p.output", "Output", "Uscita" },
        { "k.pattern", "Pattern", "Schema" },
        { "k.steps", "Length", "Lunghezza" },
        { "k.sync", "Step length", "Durata passo" },
        { "k.rate", "Free rate", "Velocit\xc3\xa0" },
        { "k.swing", "Swing", "Swing" },
        { "k.retrigger", "Restart from", "Riparte da" },
        { "k.gate", "Gate length", "Durata gate" },
        { "k.attack", "Attack", "Attacco" },
        { "k.release", "Release", "Rilascio" },
        { "k.depth", "Depth", "Profondit\xc3\xa0" },
        { "k.accent", "Accent", "Accento" },
        { "k.resonance", "Resonance", "Risonanza" },
        { "k.panOn", "Pan lane", "Corsia pan" },
        { "k.filterOn", "Filter lane", "Corsia filtro" },
        { "k.mix", "Mix", "Mix" },
        { "k.output", "Output", "Uscita" },
        { "l.level", "Level", "Livello" },
        { "l.chance", "Probability", "Probabilit\xc3\xa0" },
        { "l.pan", "Pan", "Pan" },
        { "l.filter", "Filter", "Filtro" },
        { "l.tie", "TIE", "LEGA" },
        { "l.accent", "ACC", "ACC" },
        { "choice.Host", "Host", "Host" },
        { "choice.Input", "Input", "Ingresso" },
        { "choice.Custom", "Custom", "Personale" },
        { "choice.Straight sixteenths", "Straight sixteenths", "Sedicesimi pieni" },
        { "choice.Eighths", "Eighths", "Ottavi" },
        { "choice.Three and a rest", "Three and a rest", "Tre e pausa" },
        { "choice.Quarters", "Quarters", "Quarti" },
        { "choice.Gallop", "Gallop", "Galoppo" },
        { "choice.Dotted eighths", "Dotted eighths", "Ottavi puntati" },
        { "choice.Two and a rest", "Two and a rest", "Due e pausa" },
        { "choice.Break", "Break", "Stacco" },
        { "choice.Tied pairs", "Tied pairs", "Coppie legate" },
        { "choice.Soft accents", "Soft accents", "Accenti morbidi" },
        { "choice.Offbeats", "Offbeats", "Controtempo" },
        { "choice.Long and short", "Long and short", "Lunghe e corte" },
        { "choice.Falling", "Falling", "Discesa" },
        { "choice.Rising", "Rising", "Salita" },
        { "choice.Syncopated", "Syncopated", "Sincopato" },
        { "choice.Hold and stutter", "Hold and stutter", "Tenuta e scatti" },
        { "m.in", "IN", "IN" },
        { "m.out", "OUT", "OUT" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
    sync::registerStrings();
}
} // namespace ofx::slicer
