#include "PluginTemplateStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::pluginTemplate
{
namespace
{
    using ofx::StringEntry;

    // { key, English, Italian }. UTF-8 escapes for accented letters, e.g. "\xc3\xa0" = a grave.
    // Choice items use the key "choice.<English item text>".
    const StringEntry kStrings[] = {
        { "panel.main", "Main", "Principale" },
        { "k.gain", "Gain", "Guadagno" },
        { "c.mode", "Mode", "Modo" },
        { "choice.Clean", "Clean", "Pulito" },
        { "choice.Soft", "Soft", "Morbido" },
        { "m.out", "OUT", "OUT" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::pluginTemplate