#include "StereoWidthStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::stereowidth
{
namespace
{
    using ofx::StringEntry;
    const StringEntry kStrings[] = {
        { "p.image", "Image", "Immagine" },
        { "p.lowWidth", "Low width", "Ampiezza bassi" },
        { "p.spread", "Spreader and bass", "Spreader e bassi" },
        { "p.scope", "Stereo field", "Campo stereo" },
        { "k.gain", "Gain", "Guadagno" },
        { "k.width", "Width", "Larghezza" },
        { "k.rotation", "Rotation", "Rotazione" },
        { "k.asymmetry", "Centre shift", "Spostamento centro" },
        { "k.midGain", "Mid", "Centro" },
        { "k.sideGain", "Side", "Laterale" },
        { "k.shuffle", "Shuffle", "Shuffle" },
        { "k.shuffleFreq", "Freq", "Freq" },
        { "k.bassTrim", "Bass trim", "Corr. bassi" },
        { "k.spreadLow", "Low", "Bassi" },
        { "k.spreadMid", "Mid", "Medi" },
        { "k.spreadHigh", "High", "Alti" },
        { "k.mix", "Mix", "Mix" },
        { "k.monoBelow", "Mono below", "Mono sotto" },
        { "t.swapLR", "Swap", "Scambia" },
        { "t.invL", "Inv L", "Inv S" },
        { "t.invR", "Inv R", "Inv D" },
        { "t.midMute", "Mute", "Muto" },
        { "t.sideMute", "Mute", "Muto" },
        { "c.inputFormat", "Input", "Ingresso" },
        { "c.outputFormat", "Output", "Uscita" },
        { "c.mode", "Mode", "Modo" },
        { "choice.L/R", "L/R", "S/D" },
        { "choice.M/S", "M/S", "C/L" },
        { "choice.Width", "Width", "Ampiezza" },
        { "choice.Low width", "Low width", "Ampiezza bassi" },
        { "choice.Haas spread", "Haas spread", "Spread Haas" },
        { "m.width", "Measured width", "Larghezza misurata" },
        { "m.corr", "Correlation", "Correlazione" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::stereowidth
