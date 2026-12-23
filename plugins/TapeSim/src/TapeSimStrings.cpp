#include "TapeSimStrings.h"

#include <ofx/core/Translations.h>

namespace ofx::tapesim
{
namespace
{
    using ofx::StringEntry;
    const StringEntry kStrings[] = {
        { "panel.machine", "Machine", "Macchina" },
        { "panel.levels", "Levels and tape", "Livelli e nastro" },
        { "panel.tone", "Tone and noise", "Tono e rumore" },
        { "panel.motion", "Motion", "Movimento" },
        { "panel.quality", "Condition", "Condizioni" },
        { "panel.reels", "Transport", "Trasporto" },
        { "panel.delay", "Tape delay", "Eco a nastro" },
        { "panel.heads", "Playback heads", "Testine di lettura" },

        { "c.machine", "Machine", "Macchina" },
        { "c.speed", "Speed", "Velocit\xc3\xa0" },
        { "c.tapeType", "Tape type", "Tipo di nastro" },
        { "c.preEmphasis", "Equalisation", "Equalizzazione" },
        { "c.delayMode", "Mode", "Modo" },
        { "c.delaySync", "Sync", "Sincronia" },

        { "t.linkIO", "Gain compensation", "Compensa guadagno" },
        { "t.outClip", "Output clip", "Clip in uscita" },

        { "k.inputLevel", "Input", "Ingresso" },
        { "k.outputLevel", "Output", "Uscita" },
        { "k.bias", "Bias", "Bias" },
        { "k.saturation", "Saturation", "Saturazione" },
        { "k.headroom", "Headroom", "Headroom" },
        { "k.headBump", "Head bump", "Bump testina" },
        { "k.hiss", "Hiss", "Fruscio" },
        { "k.asperity", "Asperity", "Asperit\xc3\xa0" },
        { "k.crosstalk", "Crosstalk", "Diafonia" },
        { "k.wowDepth", "Wow", "Wow" },
        { "k.wowRate", "Wow rate", "Vel. wow" },
        { "k.flutterDepth", "Flutter", "Flutter" },
        { "k.flutterRate", "Flutter rate", "Vel. flutter" },
        { "k.motorQuality", "Speed stability", "Stabilit\xc3\xa0 velocit\xc3\xa0" },
        { "k.headQuality", "Head condition", "Stato testina" },
        { "k.tapeQuality", "Tape condition", "Stato nastro" },
        { "k.delayTimeL", "Time L", "Tempo sx" },
        { "k.delayTimeR", "Time R", "Tempo dx" },
        { "k.delayFeedback", "Feedback", "Feedback" },
        { "k.delayHP", "High-pass", "Passa-alto" },
        { "k.delayLP", "Low-pass", "Passa-basso" },
        { "k.delayWet", "Wet", "Eco" },
        { "k.headLevel1", "Level 1", "Livello 1" },
        { "k.headLevel2", "Level 2", "Livello 2" },
        { "k.headLevel3", "Level 3", "Livello 3" },
        { "k.headLevel4", "Level 4", "Livello 4" },
        { "k.headPan1", "Pan 1", "Pan 1" },
        { "k.headPan2", "Pan 2", "Pan 2" },
        { "k.headPan3", "Pan 3", "Pan 3" },
        { "k.headPan4", "Pan 4", "Pan 4" },
        { "k.headDistance1", "Dist. 1", "Dist. 1" },
        { "k.headDistance2", "Dist. 2", "Dist. 2" },
        { "k.headDistance3", "Dist. 3", "Dist. 3" },
        { "k.headDistance4", "Dist. 4", "Dist. 4" },

        { "choice.Reel 2-track", "Reel 2-track", "Bobina 2 tracce" },
        { "choice.Reel multitrack", "Reel multitrack", "Bobina multitraccia" },
        { "choice.Cassette", "Cassette", "Cassetta" },
        { "choice.1.875 ips", "1.875 ips", "1,875 ips" },
        { "choice.7.5 ips", "7.5 ips", "7,5 ips" },
        { "choice.15 ips", "15 ips", "15 ips" },
        { "choice.30 ips", "30 ips", "30 ips" },
        { "choice.Low output", "Low output", "Uscita bassa" },
        { "choice.Standard", "Standard", "Standard" },
        { "choice.High output", "High output", "Uscita alta" },
        { "choice.NAB", "NAB", "NAB" },
        { "choice.IEC", "IEC", "IEC" },
        { "choice.Slap", "Slap", "Slap" },
        { "choice.Feedback", "Feedback", "Feedback" },
        { "choice.Multi-head", "Multi-head", "Multitestina" },
        { "choice.1/16", "1/16", "1/16" },
        { "choice.1/8", "1/8", "1/8" },
        { "choice.1/8T", "1/8T", "1/8T" },
        { "choice.1/8D", "1/8D", "1/8D" },
        { "choice.1/4", "1/4", "1/4" },
        { "choice.1/4D", "1/4D", "1/4D" },
        { "choice.1/2", "1/2", "1/2" },
        { "choice.1/1", "1/1", "1/1" },

        { "m.in", "IN", "IN" },
        { "m.out", "OUT", "OUT" },
        { "m.flux", "TAPE", "NASTRO" },
    };
} // namespace

void registerStrings()
{
    ofx::core::Translations::get().registerStrings (kStrings);
}
} // namespace ofx::tapesim
