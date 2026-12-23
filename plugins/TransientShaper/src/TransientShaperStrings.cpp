#include "TransientShaperStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::transientshaper
{
namespace
{
    using ofx::StringEntry;

    const StringEntry kStrings[] = {
        { "panel.attack", "Attack", "Attacco" },
        { "panel.sustain", "Sustain", "Sustain" },
        { "panel.bands", "Multiband", "Multibanda" },
        { "panel.output", "Output", "Uscita" },
        { "c.mode", "Mode", "Modo" },
        { "c.shape", "Curve", "Curva" },
        { "c.guard", "Output protection", "Protezione uscita" },
        { "c.listen", "Listen", "Ascolto" },
        { "k.amount", "Amount", "Quantit\xc3\xa0" },
        { "k.sens", "Sens", "Sensib." },
        { "k.duration", "Length", "Lunghezza" },
        { "k.xover1", "Xover 1", "Cross 1" },
        { "k.xover2", "Xover 2", "Cross 2" },
        { "k.xover3", "Xover 3", "Cross 3" },
        { "k.mix", "Mix", "Mix" },
        { "k.output", "Output", "Uscita" },
        { "t.on", "On", "Attivo" },
        { "band.title", "Band", "Banda" },
        { "m.in", "IN", "IN" },
        { "m.out", "OUT", "OUT" },
        { "m.atk", "ATK", "ATT" },
        { "m.sus", "SUS", "SUS" },
        { "choice.Wide", "Wide", "Banda larga" },
        { "choice.Multiband", "Multiband", "Multibanda" },
        { "choice.Sharp", "Sharp", "Netto" },
        { "choice.Soft", "Soft", "Morbido" },
        { "choice.Soft clip", "Soft clip", "Clip morbido" },
        { "choice.Limiter", "Limiter", "Limitatore" },
        { "choice.Attack only", "Attack only", "Solo attacco" },
        { "choice.Sustain only", "Sustain only", "Solo sustain" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::transientshaper
