#include "PhaseAlignStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::phasealign
{
namespace
{
    using ofx::StringEntry;
    const StringEntry kStrings[] = {
        { "panel.main", "Alignment", "Allineamento" },
        { "panel.pathA", "Path A", "Percorso A" },
        { "panel.pathB", "Path B", "Percorso B" },
        { "panel.capture", "Capture", "Cattura" },
        { "panel.subL", "Sub left", "Sub sinistro" },
        { "panel.subR", "Sub right", "Sub destro" },
        { "panel.xover", "Crossover", "Crossover" },
        { "c.mode", "Mode", "Modo" },
        { "c.monitor", "Monitor", "Ascolto" },
        { "c.apType1", "Allpass 1", "Passa-tutto 1" },
        { "c.apType2", "Allpass 2", "Passa-tutto 2" },
        { "k.gain", "Gain", "Guadagno" },
        { "k.delay", "Delay", "Ritardo" },
        { "k.apFreq", "Freq", "Freq" },
        { "k.apQ", "Q", "Q" },
        { "k.xover", "Crossover", "Crossover" },
        { "k.subDelay", "Sub delay", "Ritardo sub" },
        { "k.subGain", "Sub gain", "Guadagno sub" },
        { "t.flip", "Flip polarity", "Inverti fase" },
        { "t.link", "Link L/R", "Collega S/D" },
        { "t.soloTops", "Solo tops", "Solo alti" },
        { "t.soloSubs", "Solo subs", "Solo sub" },
        { "b.capture", "Capture 2 s", "Cattura 2 s" },
        { "b.apply", "Apply", "Applica" },
        { "t.capturing", "Recording...", "Registrazione..." },
        { "t.noCapture", "No capture yet", "Nessuna cattura" },
        { "t.result", "Delay", "Ritardo" },
        { "t.corr", "Correlation", "Correlazione" },
        { "t.inverted", "inverted", "invertita" },
        { "t.aligned", "B shifted by the suggested delay", "B spostato del ritardo suggerito" },
        { "choice.Align", "Align", "Allinea" },
        { "choice.Sub/Top", "Sub/Top", "Sub/Alti" },
        { "choice.A", "A", "A" },
        { "choice.B", "B", "B" },
        { "choice.Sum", "Sum", "Somma" },
        { "choice.Difference", "Difference", "Differenza" },
        { "choice.1st order", "1st order", "1\xc2\xb0 ordine" },
        { "choice.2nd order", "2nd order", "2\xc2\xb0 ordine" },
        { "choice.Shelf", "Shelf", "Shelf" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::phasealign
