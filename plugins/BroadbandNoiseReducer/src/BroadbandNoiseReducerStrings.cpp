#include "BroadbandNoiseReducerStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::broadbandnoisereducer
{
namespace
{
    using ofx::StringEntry;
    const StringEntry kStrings[] = {
        { "panel.main", "Noise reduction", "Riduzione del rumore" },
        { "panel.time", "Dynamics and smoothing", "Dinamica e smussamento" },
        { "panel.learn", "Profile and high shelf", "Profilo e shelf alto" },
        { "panel.hiss", "Hiss and tone", "Fruscio e timbro" },
        { "panel.bands", "Bias bands (frequency / threshold / reduction)", "Bande di correzione (frequenza / soglia / riduzione)" },
        { "panel.dialogue", "Dialogue bands", "Bande dialogo" },
        { "panel.meters", "Meters", "Livelli" },
        { "k.amount", "Amount", "Quantit\xc3\xa0" },
        { "k.threshold", "Threshold", "Soglia" },
        { "k.reduction", "Reduction", "Riduzione" },
        { "k.attack", "Attack", "Attacco" },
        { "k.release", "Release", "Rilascio" },
        { "k.smoothing", "Smoothing", "Smussamento" },
        { "k.transients", "Transients", "Transienti" },
        { "k.hfFreq", "HF freq", "Freq. alte" },
        { "k.hfGain", "HF extra", "Extra alte" },
        { "k.hissRed", "Hiss red.", "Rid. fruscio" },
        { "k.hissCut", "Hiss cutoff", "Taglio fruscio" },
        { "k.warmth", "Warmth", "Calore" },
        { "k.bandQ", "Band Q", "Q bande" },
        { "t.learn", "Learn", "Impara" },
        { "t.adaptive", "Adaptive", "Adattivo" },
        { "t.listen", "Noise only", "Solo rumore" },
        { "t.deHiss", "De-hiss", "Anti-fruscio" },
        { "t.midSide", "Mid/Side", "Centro/Lati" },
        { "t.suggest", "Suggest", "Suggerisci" },
        { "choice.Output", "Output", "Uscita" },
        { "choice.Noise only", "Noise only", "Solo rumore" },
        { "c.mode", "Mode", "Modalit\xc3\xa0" },
        { "c.resolution", "Resolution", "Risoluzione" },
        { "choice.Simple", "Simple", "Semplice" },
        { "choice.Manual", "Manual", "Manuale" },
        { "choice.Adaptive", "Adaptive", "Adattivo" },
        { "choice.Dialogue", "Dialogue", "Dialogo" },
        { "choice.512", "512", "512" },
        { "choice.1024", "1024", "1024" },
        { "choice.2048", "2048", "2048" },
        { "choice.4096", "4096", "4096" },
        { "choice.8192", "8192", "8192" },
        { "dn.in", "Input", "Ingresso" },
        { "dn.out", "Output", "Uscita" },
        { "dn.removed", "Removed", "Rimosso" },
        { "dn.line", "Noise line", "Linea del rumore" },
        { "dn.maxred", "Max reduction (right scale)", "Riduzione massima (scala a destra)" },
        { "dn.nosource", "Learn the noise or switch Adaptive on", "Impara il rumore o attiva Adattivo" },
        { "dn.simple", "Simple: only Amount is used (Threshold and Reduction ignored)",
          "Semplice: conta solo Quantit\xc3\xa0 (Soglia e Riduzione ignorate)" },
        { "dn.r.in", "in", "ing" }, { "dn.r.out", "out", "usc" }, { "dn.r.line", "line", "linea" }, { "dn.r.red", "red.", "rid." },
        { "m.red", "RED", "RID" },
        { "m.out", "OUT", "USC" },
        { "k.bf1", "F1", "F1" }, { "k.bt1", "T1", "S1" }, { "k.br1", "R1", "R1" },
        { "k.bf2", "F2", "F2" }, { "k.bt2", "T2", "S2" }, { "k.br2", "R2", "R2" },
        { "k.bf3", "F3", "F3" }, { "k.bt3", "T3", "S3" }, { "k.br3", "R3", "R3" },
        { "k.bf4", "F4", "F4" }, { "k.bt4", "T4", "S4" }, { "k.br4", "R4", "R4" },
        { "k.bf5", "F5", "F5" }, { "k.bt5", "T5", "S5" }, { "k.br5", "R5", "R5" },
        { "k.d1", "Low", "Bassi" }, { "k.d2", "Body", "Corpo" }, { "k.d3", "Mid", "Medi" }, { "k.d4", "Presence", "Presenza" },
        { "k.d5", "Air", "Aria" }, { "k.d6", "Top", "Estremo" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::broadbandnoisereducer
