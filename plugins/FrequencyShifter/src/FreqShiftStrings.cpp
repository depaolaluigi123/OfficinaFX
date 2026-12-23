#include "FreqShiftStrings.h"

#include "FreqShiftCommon.h"

#include <ofx/core/Translations.h>

#include <deque>
#include <string>
#include <vector>

namespace ofx::fshift
{
namespace
{
    using ofx::StringEntry;
    const StringEntry kStrings[] = {
        { "p.shift", "Shift", "Traslazione" },
        { "p.motion", "Motion", "Movimento" },
        { "p.feedback", "Feedback", "Feedback" },
        { "p.output", "Output", "Uscita" },
        { "k.frequency", "Frequency", "Frequenza" },
        { "k.fine", "Fine", "Ritocco" },
        { "k.spread", "Spread", "Apertura" },
        { "k.lfoRate", "Rate", "Velocit\xc3\xa0" },
        { "k.lfoDepth", "Depth", "Profondit\xc3\xa0" },
        { "k.feedback", "Feedback", "Feedback" },
        { "k.delayTime", "Delay", "Ritardo" },
        { "k.mix", "Mix", "Mix" },
        { "k.outGain", "Output", "Uscita" },
        { "t.sync", "Sync", "Sync" },
        { "c.division", "Division", "Divisione" },
        { "c.waveform", "Carrier", "Portante" },
        { "m.in", "IN", "IN" },
        { "m.out", "OUT", "OUT" },
        { "v.input", "input", "ingresso" },
        { "v.output", "output", "uscita" },
        { "choice.Shift", "Shift", "Traslazione" },
        { "choice.Ring", "Ring", "Ad anello" },
    };

    /** The "choice.<division>" keys. The texts live for the whole run of the program. */
    void registerDivisionStrings()
    {
        static std::deque<std::string> storage;
        static std::vector<StringEntry> entries;
        if (! entries.empty())
            return;
        const char* modEn[3] = { "", " dotted", " triplet" };
        const char* modIt[3] = { "", " puntato", " terzina" };
        for (int d = 0; d < 6; ++d)
            for (int m = 0; m < 3; ++m)
            {
                const std::string base = divisionBaseName (d);
                storage.push_back ("choice." + base + modEn[m]);
                storage.push_back (base + modEn[m]);
                storage.push_back (base + modIt[m]);
                const auto& key = storage[storage.size() - 3];
                const auto& en = storage[storage.size() - 2];
                const auto& it = storage[storage.size() - 1];
                entries.push_back ({ key.c_str(), en.c_str(), it.c_str() });
            }
        ofx::core::Translations::get().registerStrings (entries.data(), entries.size());
    }
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
    registerDivisionStrings();
}
} // namespace ofx::fshift
