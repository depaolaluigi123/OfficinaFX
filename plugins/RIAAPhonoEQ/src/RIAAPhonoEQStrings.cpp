#include "RIAAPhonoEQStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::riaaphonoeq
{
namespace
{
    using ofx::StringEntry;
    const StringEntry kStrings[] = {
        { "panel.eq", "Equalisation", "Equalizzazione" },
        { "panel.response", "Response", "Risposta" },
        { "c.mode", "Mode", "Modo" },
        { "c.curve", "Curve", "Curva" },
        { "k.gain", "Gain", "Guadagno" },
        { "choice.Playback", "Playback", "Riproduzione" },
        { "choice.Record", "Record", "Registrazione" },
        { "choice.RIAA", "RIAA", "RIAA" },
        { "choice.RIAA + IEC", "RIAA + IEC 20 Hz", "RIAA + IEC 20 Hz" },
        { "m.in", "IN", "IN" },
        { "m.out", "OUT", "OUT" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::riaaphonoeq
