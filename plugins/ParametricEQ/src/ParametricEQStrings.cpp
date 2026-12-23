#include "ParametricEQStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::parametriceq
{
namespace
{
    using ofx::StringEntry;

    const StringEntry kStrings[] = {
        { "panel.output", "Output", "Uscita" },
        { "panel.band", "Band", "Banda" },
        { "c.phase", "Phase mode", "Modo di fase" },
        { "c.quality", "Quality", "Qualit\xc3\xa0" },
        { "c.ab", "A/B", "A/B" },
        { "c.analyzer", "Analyzer", "Analizzatore" },
        { "c.speed", "Speed", "Velocit\xc3\xa0" },
        { "c.arange", "Range", "Gamma" },
        { "c.character", "Character", "Carattere" },
        { "t.autoGain", "Auto gain", "Auto gain" },
        { "t.invL", "Invert L", "Inverti S" },
        { "t.invR", "Invert R", "Inverti D" },
        { "b.copyAB", "Copy A > B", "Copia A > B" },
        { "b.copyBA", "Copy B > A", "Copia B > A" },
        { "k.in", "Input", "Ingresso" },
        { "k.out", "Output", "Uscita" },
        { "k.scale", "Gain amount", "Quantit\xc3\xa0 guad." },
        { "k.pan", "Pan", "Pan" },
        { "m.in", "IN", "IN" },
        { "m.out", "OUT", "OUT" },
        { "bp.on", "On", "Attiva" },
        { "bp.type", "Type", "Tipo" },
        { "bp.slope", "Slope", "Pendenza" },
        { "bp.place", "Placement", "Posizione" },
        { "bp.freq", "Frequency", "Frequenza" },
        { "bp.gain", "Gain (dB)", "Guadagno (dB)" },
        { "bp.q", "Q", "Q" },
        { "bp.dyn", "Dynamic", "Dinamica" },
        { "bp.dynSection", "Dynamics", "Dinamica" },
        { "bp.thr", "Threshold", "Soglia" },
        { "bp.range", "Range (dB)", "Gamma (dB)" },
        { "bp.attack", "Attack", "Attacco" },
        { "bp.release", "Release", "Rilascio" },
        { "note.linearDyn", "Dynamic bands are static in Linear phase mode.",
          "Le bande dinamiche sono statiche in modo fase lineare." },
        { "note.latency", "Latency", "Latenza" },
        { "note.zeroLatency", "No latency", "Nessuna latenza" },
        { "note.mono", "Mono: Left/Right/Side bands skipped", "Mono: bande Sinistro/Destro/Laterale escluse" },

        { "choice.Zero latency", "Zero latency", "Latenza zero" },
        { "choice.Natural", "Natural", "Naturale" },
        { "choice.Linear", "Linear", "Lineare" },
        { "choice.Pre", "Pre", "Pre" },
        { "choice.Post", "Post", "Post" },
        { "choice.Pre+Post", "Pre+Post", "Pre+Post" },
        { "choice.Slow", "Slow", "Lenta" },
        { "choice.Fast", "Fast", "Veloce" },
        { "choice.60 dB", "60 dB", "60 dB" },
        { "choice.90 dB", "90 dB", "90 dB" },
        { "choice.120 dB", "120 dB", "120 dB" },
        { "choice.A", "A", "A" },
        { "choice.B", "B", "B" },
        { "choice.Clean", "Clean", "Pulito" },
        { "choice.Subtle", "Subtle", "Sottile" },
        { "choice.Warm", "Warm", "Caldo" },
        { "choice.Bell", "Bell", "Campana" },
        { "choice.Low cut", "Low cut", "Taglio bassi" },
        { "choice.High cut", "High cut", "Taglio alti" },
        { "choice.Tilt shelf", "Tilt shelf", "Inclinazione" },
        { "choice.All pass", "All pass", "Passa-tutto" },
        { "choice.6 dB/oct", "6 dB/oct", "6 dB/ott" },
        { "choice.12 dB/oct", "12 dB/oct", "12 dB/ott" },
        { "choice.18 dB/oct", "18 dB/oct", "18 dB/ott" },
        { "choice.24 dB/oct", "24 dB/oct", "24 dB/ott" },
        { "choice.30 dB/oct", "30 dB/oct", "30 dB/ott" },
        { "choice.36 dB/oct", "36 dB/oct", "36 dB/ott" },
        { "choice.48 dB/oct", "48 dB/oct", "48 dB/ott" },
        { "choice.72 dB/oct", "72 dB/oct", "72 dB/ott" },
        { "choice.96 dB/oct", "96 dB/oct", "96 dB/ott" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::parametriceq
