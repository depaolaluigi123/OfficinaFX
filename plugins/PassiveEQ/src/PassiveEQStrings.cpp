#include "PassiveEQStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::passiveeq
{
namespace
{
    using ofx::StringEntry;
    const StringEntry kStrings[] = {
        { "panel.program", "Program", "Programma" },
        { "panel.mid", "Mid", "Medi" },
        { "panel.output", "Output", "Uscita" },
        { "panel.curve", "Response", "Risposta" },
        { "k.lowFreq", "Low freq", "Freq bassi" },
        { "k.lowBoost", "Low boost", "Enfasi bassi" },
        { "k.lowAtten", "Low atten", "Taglio bassi" },
        { "k.highFreq", "High freq", "Freq alti" },
        { "k.highBoost", "High boost", "Enfasi alti" },
        { "k.bandwidth", "Bandwidth", "Larghezza" },
        { "k.highAttenFreq", "Atten freq", "Freq taglio" },
        { "k.highAtten", "High atten", "Taglio alti" },
        { "k.lmFreq", "Low-mid freq", "Freq medio-bassi" },
        { "k.lmPeak", "Low-mid peak", "Picco medio-bassi" },
        { "k.midFreq", "Mid freq", "Freq medi" },
        { "k.midDip", "Mid dip", "Buca medi" },
        { "k.hmFreq", "High-mid freq", "Freq medio-alti" },
        { "k.hmPeak", "High-mid peak", "Picco medio-alti" },
        { "k.tubeDrive", "Tube drive", "Valvola" },
        { "k.gain", "Make-up", "Recupero" },
        { "s.inOn", "EQ in", "EQ inserito" },
        { "choice.Program", "Program", "Programma" },
        { "choice.Mid", "Mid", "Medi" },
        { "choice.Both", "Both", "Entrambi" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::passiveeq
