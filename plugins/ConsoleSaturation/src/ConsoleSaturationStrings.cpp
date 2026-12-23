#include "ConsoleSaturationStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::consolesaturation
{
namespace
{
    using ofx::StringEntry;
    const StringEntry kStrings[] = {
        { "panel.model", "Model", "Modello" },
        { "panel.drive", "Drive", "Drive" },
        { "panel.tone", "Tone", "Tono" },
        { "panel.stereo", "Channel", "Canale" },
        { "c.model", "Model", "Modello" },
        { "c.style", "Style", "Stile" },
        { "k.drive", "Drive", "Drive" },
        { "k.inputTrim", "Input trim", "Trim ingresso" },
        { "k.outputTrim", "Output trim", "Trim uscita" },
        { "k.mix", "Mix", "Mix" },
        { "k.highPass", "High-pass", "Passa-alto" },
        { "k.bassLift", "Bass lift", "Spinta bassi" },
        { "k.toneLow", "Tone low", "Tono bassi" },
        { "k.toneHigh", "Tone high", "Tono alti" },
        { "k.noise", "Noise", "Rumore" },
        { "k.crosstalk", "Crosstalk", "Diafonia" },
        { "k.variation", "Variation", "Variazione" },
        { "k.spread", "Spread", "Ampiezza" },
        { "t.toneNote", "Tone controls act in the Tube amp model", "I controlli di tono agiscono nel modello Tube amp" },
        { "choice.Clean console", "Clean console", "Console pulita" },
        { "choice.Warm console", "Warm console", "Console calda" },
        { "choice.Bright console", "Bright console", "Console brillante" },
        { "choice.Tube amp", "Tube amp", "Ampli a valvole" },
        { "choice.Subtle", "Subtle", "Sottile" },
        { "choice.Mojo", "Mojo", "Mojo" },
        { "m.in", "IN", "IN" },
        { "m.out", "OUT", "OUT" },
        { "m.drive", "DRIVE", "DRIVE" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::consolesaturation
