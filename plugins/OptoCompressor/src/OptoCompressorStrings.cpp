#include "OptoCompressorStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::optocompressor
{
namespace
{
    using ofx::StringEntry;

    const StringEntry kStrings[] = {
        { "panel.cell", "Optical cell", "Cella ottica" },
        { "panel.leveler", "Leveling", "Livellamento" },
        { "panel.color", "Sidechain and colour", "Sidechain e colore" },
        { "c.mode", "Mode", "Modo" },
        { "c.cell", "Cell", "Cella" },
        { "c.vu", "Meter", "Indicatore" },
        { "k.peak", "Peak reduction", "Riduzione picchi" },
        { "k.gain", "Gain", "Guadagno" },
        { "k.hf", "HF emphasis", "Enfasi HF" },
        { "k.analog", "Analog", "Analogico" },
        { "k.mix", "Mix", "Mix" },
        { "k.output", "Output", "Uscita" },
        { "v.gr", "GR dB", "GR dB" },
        { "v.in", "IN dB", "IN dB" },
        { "v.out", "OUT dB", "OUT dB" },
        { "choice.Compress", "Compress", "Comprimi" },
        { "choice.Limit", "Limit", "Limita" },
        { "choice.A", "A", "A" },
        { "choice.B", "B", "B" },
        { "choice.GR", "GR", "GR" },
        { "choice.In", "In", "Ingresso" },
        { "choice.Out", "Out", "Uscita" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::optocompressor
