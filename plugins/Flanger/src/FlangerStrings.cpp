#include "FlangerStrings.h"

#include "FlangerCommon.h"

namespace ofx::flanger
{
namespace
{
    const StringEntry kStrings[] = {
        { "panel.sweep", "Sweep", "Sweep" },
        { "panel.feedback", "Feedback", "Feedback" },
        { "panel.independent", "Independent L/R", "L/R indipendenti" },

        { "k.delay", "Delay", "Ritardo" },
        { "k.depth", "Depth", "Profondit\xc3\xa0" },
        { "k.rate", "Rate", "Velocit\xc3\xa0" },
        { "k.stereo", "Stereo", "Stereo" },
        { "k.feedback", "Feedback", "Feedback" },
        { "k.filterFreq", "Filter freq", "Freq. filtro" },
        { "k.rateR", "Rate R", "Vel. D" },
        { "k.depthR", "Depth R", "Prof. D" },
        { "k.feedbackR", "Feedback R", "Feedback D" },
        { "k.mix", "Mix", "Mix" },
        { "k.gain", "Gain", "Guadagno" },

        { "t.invertMix", "Invert mix", "Inverti mix" },
        { "t.independent", "Independent L/R", "L/R indipendenti" },
        { "t.filterOn", "Filter", "Filtro" },
        { "t.tape", "Tape (through-zero)", "Nastro (through-zero)" },
        { "t.stop", "Stop sweep", "Ferma sweep" },

        { "c.waveform", "Waveform", "Forma d'onda" },
        { "c.sync", "Sync", "Sync" },
        { "c.filterType", "Filter type", "Tipo filtro" },

        { "choice.Exp", "Exp", "Esponenziale" },
        { "choice.Random", "Random", "Casuale" },

        { "m.in", "IN", "IN" },
        { "m.out", "OUT", "OUT" },
    };
} // namespace

void registerStrings()
{
    core::Translations::get().registerStrings (kStrings, std::size (kStrings));
    util::registerSyncStrings();
}
} // namespace ofx::flanger