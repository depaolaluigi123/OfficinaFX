#include "VocoderStrings.h"

#include <ofx/core/Translations.h>

#include <string>
#include <vector>

namespace ofx::vocoder
{
namespace
{
    using ofx::StringEntry;
    const StringEntry kStrings[] = {
        { "panel.bands", "Band levels", "Livelli delle bande" },
        { "panel.analysis", "Vocoder", "Vocoder" },
        { "panel.carrier", "Carrier", "Portante" },
        { "panel.mix", "Mix", "Mix" },
        { "panel.out", "Output", "Uscita" },
        { "panel.voices", "Fixed voices (no MIDI)", "Voci fisse (senza MIDI)" },
        { "panel.eq", "Voice EQ", "EQ della voce" },
        { "k.bands", "Bands", "Bande" },
        { "k.formantShift", "Formant", "Formante" },
        { "k.smoothing", "Attack", "Attacco" },
        { "k.release", "Release", "Rilascio" },
        { "k.spread", "Spread", "Apertura" },
        { "k.sustain", "Sustain", "Tenuta" },
        { "k.tune", "Tune", "Intonazione" },
        { "k.detune", "Detune", "Scordatura" },
        { "k.pulseWidth", "Width", "Larghezza" },
        { "k.synthLevel", "Synth", "Synth" },
        { "k.scLevel", "Sidechain", "Sidechain" },
        { "k.noiseMix", "Noise", "Rumore" },
        { "k.noiseFilter", "Noise HP", "HP rumore" },
        { "k.modMix", "Voice", "Voce" },
        { "k.carMix", "Carrier", "Portante" },
        { "k.vocMix", "Vocoder", "Vocoder" },
        { "k.outGain", "Output", "Uscita" },
        { "c.synthWave", "Wave", "Onda" },
        { "choice.Saw", "Saw", "Dente di sega" },
        { "choice.Square", "Square", "Quadra" },
        { "choice.Pulse", "Pulse", "Impulso" },
        { "choice.Supersaw", "Supersaw", "Supersaw" },
        { "t.mute", "Mute", "Muto" },
        { "t.solo", "Solo", "Solo" },
        { "m.out", "OUT", "OUT" },
    };

    /** Keys of the indexed knobs (note1..8, eqg1..5, eqf1..5, eqq1..5); storage lives for the whole process. */
    const std::vector<StringEntry>& indexedStrings()
    {
        static std::vector<std::string> text;
        static std::vector<StringEntry> entries;
        if (entries.empty())
        {
            text.reserve (64);
            auto add = [&] (const std::string& key, const std::string& en, const std::string& it)
            {
                text.push_back (key);
                text.push_back (en);
                text.push_back (it);
            };
            for (int k = 1; k <= 8; ++k)
                add ("k.note" + std::to_string (k), "Note " + std::to_string (k), "Nota " + std::to_string (k));
            for (int k = 1; k <= 5; ++k)
            {
                const auto n = std::to_string (k);
                add ("k.eqg" + n, "Gain " + n, "Guad. " + n);
                add ("k.eqf" + n, "Freq " + n, "Freq. " + n);
                add ("k.eqq" + n, "Q " + n, "Q " + n);
            }
            for (size_t i = 0; i + 2 < text.size() + 1; i += 3)
                entries.push_back ({ text[i].c_str(), text[i + 1].c_str(), text[i + 2].c_str() });
        }
        return entries;
    }
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
    const auto& extra = indexedStrings();
    ofx::core::Translations::get().registerStrings (extra.data(), extra.size());
}
} // namespace ofx::vocoder
