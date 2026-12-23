#include "AnalogizerStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::analogizer
{
namespace
{
    using ofx::StringEntry;
    const StringEntry kStrings[] = {
        { "m.in", "IN", "IN" },
        { "m.out", "OUT", "OUT" },
        { "t.switch", "ANALOGIZE", "ANALOGIZZA" },
        { "led.ch1", "CH1", "CH1" },
        { "led.ch2", "CH2", "CH2" },
        { "k.intensity", "Intensity", "Intensità" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::analogizer
