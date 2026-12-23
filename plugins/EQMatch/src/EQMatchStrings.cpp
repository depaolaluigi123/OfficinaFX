#include "EQMatchStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::eqmatch
{
namespace
{
    using ofx::StringEntry;
    const StringEntry kStrings[] = {
        { "eqm.panel.learn", "Learn", "Apprendimento" },
        { "eqm.panel.shape", "Matching curve", "Curva di correzione" },
        { "eqm.panel.range", "Range and level", "Gamma e livello" },
        { "eqm.amount", "Amount", "Quantit\xc3\xa0" },
        { "eqm.smoothing", "Smoothing", "Levigatura" },
        { "eqm.maxGain", "Max gain", "Guad. max" },
        { "eqm.low", "Low freq", "Freq. bassa" },
        { "eqm.high", "High freq", "Freq. alta" },
        { "eqm.out", "Output", "Uscita" },
        { "eqm.phase", "Phase", "Fase" },
        { "eqm.levelMatch", "Level match", "Pareggia livello" },
        { "eqm.meter.in", "IN", "IN" },
        { "eqm.meter.out", "OUT", "OUT" },
        { "eqm.learnSource", "Learn source", "Impara sorgente" },
        { "eqm.learnReference", "Learn reference", "Impara riferimento" },
        { "eqm.empty", "empty", "vuoto" },
        { "eqm.clearSource", "Clear source", "Azzera sorgente" },
        { "eqm.clearReference", "Clear reference", "Azzera riferimento" },
        { "eqm.swap", "Swap", "Scambia" },
        { "eqm.loadFile", "Load reference file...", "Carica file di riferimento..." },
        { "eqm.chooseFile", "Choose the reference audio file", "Scegli il file audio di riferimento" },
        { "eqm.file", "File: ", "File: " },
        { "eqm.loading", "Reading the file...", "Lettura del file..." },
        { "eqm.err.read", "This file cannot be read as audio.", "Impossibile leggere questo file come audio." },
        { "eqm.err.quiet", "The file is too quiet or too short to measure.",
          "Il file \xc3\xa8 troppo silenzioso o breve per essere misurato." },
        { "eqm.curve.source", "Source", "Sorgente" },
        { "eqm.curve.reference", "Reference", "Riferimento" },
        { "eqm.curve.eq", "EQ applied", "EQ applicata" },
        { "eqm.hint.source", "Measuring the source: play the whole track.", "Misuro la sorgente: riproduci tutto il brano." },
        { "eqm.hint.reference", "Measuring the reference (sidechain if connected).",
          "Misuro il riferimento (sidechain se collegato)." },
        { "eqm.hint.noSource", "Press Learn source and play the track to correct.",
          "Premi Impara sorgente e riproduci il brano da correggere." },
        { "eqm.hint.noReference", "Now learn the reference or load a file.", "Ora impara il riferimento o carica un file." },
        { "eqm.hint.ready", "Both curves are ready: the green line is the EQ applied.",
          "Le due curve sono pronte: la linea verde \xc3\xa8 l'EQ applicata." },
        { "choice.Linear", "Linear", "Lineare" },
        { "choice.Minimum", "Minimum", "Minima" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::eqmatch
