#include "LoudnessMeterStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::loudnessmeter
{
namespace
{
    using ofx::StringEntry;
    const StringEntry kStrings[] = {
        { "panel.target", "Target", "Obiettivo" },
        { "panel.range", "Range and scale", "Intervallo e scala" },
        { "panel.options", "Measurement", "Misura" },
        { "panel.history", "History", "Storico" },
        { "panel.loudness", "Loudness", "Loudness" },
        { "c.preset", "Standard", "Standard" },
        { "c.scale", "History range", "Scala storico" },
        { "c.channels", "Channels", "Canali" },
        { "c.integration", "Integration", "Integrazione" },
        { "c.meterMode", "Bar meters", "Barre" },
        { "k.target", "Target", "Obiettivo" },
        { "k.truePeakMax", "Max TP", "TP max" },
        { "k.shortMax", "Short max", "Breve max" },
        { "k.shortMin", "Short min", "Breve min" },
        { "k.inputGain", "Input gain", "Gain ingr." },
        { "k.hpFreq", "HP freq", "Freq PA" },
        { "k.lpFreq", "LP freq", "Freq PB" },
        { "t.follow", "Sync to playback", "Segui riproduzione" },
        { "t.limiter", "TP limiter", "Limiter TP" },
        { "t.hp", "High-pass filter", "Filtro passa-alto" },
        { "t.lp", "Low-pass filter", "Filtro passa-basso" },
        { "m.ppm", "PPM", "PPM" },
        { "t.over", "Overs", "Overload" },
        { "t.momentary", "Momentary", "Momentaneo" },
        { "t.short", "Short-term", "Breve termine" },
        { "t.target", "Target", "Obiettivo" },
        { "choice.EBU R128 -23", "EBU R128 -23", "EBU R128 -23" },
        { "choice.ATSC -24", "ATSC -24", "ATSC -24" },
        { "choice.Streaming -14", "Streaming -14", "Streaming -14" },
        { "choice.Podcast -16", "Podcast -16", "Podcast -16" },
        { "choice.Custom", "Custom", "Personalizzato" },
        { "choice.EBU +9", "EBU +9", "EBU +9" },
        { "choice.EBU +18", "EBU +18", "EBU +18" },
        { "choice.Mono", "Mono", "Mono" },
        { "choice.Play", "Play", "Avvia" },
        { "choice.Pause", "Pause", "Pausa" },
        { "choice.Reset", "Reset", "Azzera" },
        { "choice.L/R", "L/R", "S/D" },
        { "choice.Sum/Diff", "Sum/Diff", "Somma/Diff" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::loudnessmeter
