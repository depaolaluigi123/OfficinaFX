#include "MidSideBalanceStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::midsidebalance
{
namespace
{
    using ofx::StringEntry;
    const StringEntry kStrings[] = {
        { "p.levels", "Centre and sides", "Centro e laterali" },
        { "p.monitor", "Monitor", "Monitor" },
        { "k.center", "Centre", "Centro" },
        { "k.sides", "Sides", "Laterali" },
        { "k.low", "Low", "Bassi" },
        { "k.high", "High", "Alti" },
        { "k.punch", "Punch", "Punch" },
        { "k.crossoverLow", "Low split", "Taglio bassi" },
        { "k.crossoverHigh", "High split", "Taglio alti" },
        { "k.masterGain", "Output", "Uscita" },
        { "m.corr", "L/R correlation", "Correlazione S/D" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::midsidebalance
