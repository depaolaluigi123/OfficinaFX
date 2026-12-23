#include "FilterStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::filter
{
namespace
{
    using ofx::StringEntry;
    const StringEntry kStrings[] = {
        { "panel.filter", "Filter", "Filtro" },
        { "panel.lfo", "LFO", "LFO" },
        { "panel.seq", "Sequencer", "Sequencer" },
        { "panel.env", "Envelope", "Inviluppo" },
        { "panel.delay", "Delay", "Delay" },
        { "panel.utility", "Utility", "Utilità" },
        { "panel.response", "Response", "Risposta" },
        { "k.cutoff", "Cutoff", "Taglio" },
        { "k.resonance", "Resonance", "Risonanza" },
        { "k.drive", "Drive", "Saturazione" },
        { "k.crush", "Bit crush", "Riduzione bit" },
        { "k.lfoAmt", "To cutoff", "Su taglio" },
        { "k.lfoRes", "To resonance", "Su risonanza" },
        { "k.lfoRate", "Rate", "Velocità" },
        { "k.stereoPhase", "Stereo phase", "Fase stereo" },
        { "k.seqAmt", "To cutoff", "Su taglio" },
        { "k.seqRes", "To resonance", "Su risonanza" },
        { "k.seqSteps", "Steps", "Passi" },
        { "k.seqSwing", "Swing", "Swing" },
        { "k.seqSmooth", "Smooth", "Morbidezza" },
        { "k.envAmt", "To cutoff", "Su taglio" },
        { "k.envRes", "To resonance", "Su risonanza" },
        { "k.envAttack", "Attack", "Attacco" },
        { "k.envRelease", "Release", "Rilascio" },
        { "k.envSens", "Sensitivity", "Sensibilità" },
        { "k.delayTime", "Time", "Tempo" },
        { "k.delayFeedback", "Feedback", "Feedback" },
        { "k.delayMix", "Mix", "Mix" },
        { "k.mix", "Mix", "Mix" },
        { "k.outGain", "Output", "Uscita" },
        { "k.hpf", "High-pass", "Passa-alto" },
        { "k.lpf", "Low-pass", "Passa-basso" },
        { "k.hpfR", "High-pass R", "Passa-alto D" },
        { "k.lpfR", "Low-pass R", "Passa-basso D" },
        { "c.type", "Type", "Tipo" },
        { "c.slope", "Slope", "Pendenza" },
        { "c.lfoShape", "Shape", "Forma" },
        { "c.lfoDiv", "Division", "Divisione" },
        { "c.seqRate", "Rate", "Velocità" },
        { "c.delayDiv", "Division", "Divisione" },
        { "c.route", "Routing", "Instradamento" },
        { "s.lfoSync", "Sync", "Sincro" },
        { "s.delayOn", "Delay on", "Delay attivo" },
        { "s.delaySync", "Sync", "Sincro" },
        { "s.link", "Link L/R", "Collega S/D" },
        { "choice.Low-pass", "Low-pass", "Passa-basso" },
        { "choice.High-pass", "High-pass", "Passa-alto" },
        { "choice.Band-pass", "Band-pass", "Passa-banda" },
        { "choice.Notch", "Notch", "Elimina-banda" },
        { "choice.Peak", "Peak", "Picco" },
        { "choice.Comb", "Comb", "Pettine" },
        { "choice.Formant", "Formant", "Formante" },
        { "choice.12 dB/oct", "12 dB/oct", "12 dB/ott" },
        { "choice.24 dB/oct", "24 dB/oct", "24 dB/ott" },
        { "choice.Sine", "Sine", "Seno" },
        { "choice.Triangle", "Triangle", "Triangolo" },
        { "choice.Saw", "Saw", "Dente di sega" },
        { "choice.Square", "Square", "Quadra" },
        { "choice.Random", "Random", "Casuale" },
        { "choice.1/32", "1/32", "1/32" },
        { "choice.1/16T", "1/16 triplet", "1/16 terzina" },
        { "choice.1/16", "1/16", "1/16" },
        { "choice.1/16D", "1/16 dotted", "1/16 puntata" },
        { "choice.1/8T", "1/8 triplet", "1/8 terzina" },
        { "choice.1/8", "1/8", "1/8" },
        { "choice.1/8D", "1/8 dotted", "1/8 puntata" },
        { "choice.1/4T", "1/4 triplet", "1/4 terzina" },
        { "choice.1/4", "1/4", "1/4" },
        { "choice.1/4D", "1/4 dotted", "1/4 puntata" },
        { "choice.1/2", "1/2", "1/2" },
        { "choice.1 bar", "1 bar", "1 battuta" },
        { "choice.Filter to Delay", "Filter to Delay", "Filtro verso Delay" },
        { "choice.Delay to Filter", "Delay to Filter", "Delay verso Filtro" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::filter
