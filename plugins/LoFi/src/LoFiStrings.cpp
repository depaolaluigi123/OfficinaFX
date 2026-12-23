#include "LoFiStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::lofi
{
namespace
{
    using ofx::StringEntry;
    const StringEntry kStrings[] = {
        { "panel.crush", "Degradation", "Degrado" },
        { "panel.tone", "Filters and output", "Filtri e uscita" },
        { "c.aliasing", "Aliasing", "Aliasing" },
        { "k.linkResampler", "Link", "Collega" },
        { "k.bitDepth", "Bit depth", "Profondit\xc3\xa0 bit" },
        { "k.sampleRate", "Rate", "Frequenza" },
        { "k.jitter", "Jitter", "Jitter" },
        { "k.saturation", "Saturation", "Saturazione" },
        { "k.power", "Effect amount", "Quantit\xc3\xa0 effetto" },
        { "k.lpPre", "Input filter", "Filtro ingresso" },
        { "k.lpPost", "Output filter", "Filtro uscita" },
        { "k.mix", "Mix", "Mix" },
        { "k.inGain", "Input", "Ingresso" },
        { "k.outGain", "Output", "Uscita" },
        { "choice.Raw", "Raw", "Grezzo" },
        { "choice.Filtered", "Filtered", "Filtrato" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::lofi
