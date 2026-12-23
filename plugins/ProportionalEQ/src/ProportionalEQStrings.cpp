#include "ProportionalEQStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::proportionaleq
{
namespace
{
    using ofx::StringEntry;
    const StringEntry kStrings[] = {
        { "panel.bands3", "3-band", "3 bande" },
        { "panel.bands4", "4-band", "4 bande" },
        { "panel.graphic", "10-band graphic", "Grafico a 10 bande" },
        { "panel.layout", "Layout", "Disposizione" },
        { "panel.output", "Output", "Uscita" },
        { "c.layout", "Layout", "Disposizione" },
        { "k.freq", "Freq", "Freq" },
        { "k.gain", "Gain", "Guadagno" },
        { "k.low", "Low", "Bassi" },
        { "k.lowMid", "Low-mid", "Medio-bassi" },
        { "k.mid", "Mid", "Medi" },
        { "k.highMid", "High-mid", "Medio-alti" },
        { "k.high", "High", "Alti" },
        { "k.analog", "Analog", "Analogico" },
        { "k.outGain", "Output", "Uscita" },
        { "s.peak", "Peak", "Picco" },
        { "s.stepped", "2 dB steps", "Passi da 2 dB" },
        { "s.bandLimit", "Band limit", "Limite di banda" },
        { "s.polarity", "Polarity", "Polarit\xc3\xa0" },
        { "s.inOn", "EQ in", "EQ inserito" },
        { "choice.3-Band", "3-Band", "3 bande" },
        { "choice.4-Band", "4-Band", "4 bande" },
        { "choice.10-Band", "10-Band", "10 bande" },
        { "k.gr1", "31", "31" },
        { "k.gr2", "63", "63" },
        { "k.gr3", "125", "125" },
        { "k.gr4", "250", "250" },
        { "k.gr5", "500", "500" },
        { "k.gr6", "1k", "1k" },
        { "k.gr7", "2k", "2k" },
        { "k.gr8", "4k", "4k" },
        { "k.gr9", "8k", "8k" },
        { "k.gr10", "16k", "16k" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::proportionaleq
