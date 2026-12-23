#include "ConsoleEQStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::consoleeq
{
namespace
{
    using ofx::StringEntry;
    const StringEntry kStrings[] = {
        { "panel.filters", "Filters", "Filtri" },
        { "panel.lf", "LF", "BF" },
        { "panel.lmf", "LMF", "MBF" },
        { "panel.hmf", "HMF", "MAF" },
        { "panel.hf", "HF", "AF" },
        { "panel.output", "Output", "Uscita" },
        { "panel.curve", "Curve", "Curva" },
        { "k.hpf", "High-pass", "Passa-alto" },
        { "k.lpf", "Low-pass", "Passa-basso" },
        { "k.gain", "Gain", "Guadagno" },
        { "k.freq", "Freq", "Freq" },
        { "k.q", "Q", "Q" },
        { "k.analog", "Analog", "Analogico" },
        { "k.outGain", "Output", "Uscita" },
        { "s.bell", "Bell", "Campana" },
        { "s.div3", "LMF ÷3", "LMF ÷3" },
        { "s.mul3", "HMF ×3", "HMF ×3" },
        { "s.eqIn", "EQ in", "EQ inserito" },
        { "s.phaseRev", "Phase reverse", "Fase invertita" },
        { "choice.Gain-dependent Q", "Gain-dependent Q", "Q dipendente dal guadagno" },
        { "choice.Constant Q", "Constant Q", "Q costante" },
        { "t.flavour", "Flavour", "Carattere" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::consoleeq
