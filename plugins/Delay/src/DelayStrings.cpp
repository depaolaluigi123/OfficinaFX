#include "DelayStrings.h"

#include "DelayCommon.h"

namespace ofx::delay
{
namespace
{
    const StringEntry kStrings[] = {
        // panels
        { "panel.delay", "Delay", "Delay" },
        { "panel.tone", "Tone and motion", "Tono e movimento" },
        { "panel.stereo", "Stereo and ducking", "Stereo e ducking" },
        { "panel.echo", "Echo", "Eco" },
        { "panel.multitap", "Multi-tap", "Multi-tap" },
        { "panel.multiband", "Multiband", "Multibanda" },
        { "panel.machine", "Machine", "Macchina" },
        { "l.record", "REC", "REG" },
        { "l.erase", "ERASE", "CANC" },
        { "l.recShort", "REC SHORT", "REG CORTA" },
        { "l.recLong", "REC LONG", "REG LUNGA" },
        { "l.tapeSpeed", "Tape speed", "Velocità nastro" },
        { "l.drumSpeed", "Drum speed", "Velocità tamburo" },
        { "l.discSpeed", "Disc speed", "Velocità disco" },

        // knobs
        { "k.time", "Time", "Tempo" },
        { "k.feedback", "Feedback", "Feedback" },
        { "k.mix", "Mix", "Mix" },
        { "k.output", "Output", "Uscita" },
        { "k.hiPass", "High-pass", "Passa-alto" },
        { "k.loPass", "Low-pass", "Passa-basso" },
        { "k.modRate", "Modulation rate", "Velocità modulazione" },
        { "k.modDepth", "Modulation depth", "Profondità modulazione" },
        { "k.width", "Width", "Ampiezza" },
        { "k.duck", "Duck", "Duck" },
        { "k.duckRelease", "Duck rel.", "Ril. duck" },
        { "k.offset", "R/L time", "Tempo D/S" },
        { "k.gain", "Gain", "Guad." },
        { "k.pan", "Pan", "Pan" },
        { "k.freq", "Freq", "Freq" },
        { "k.split1", "Split 1", "Taglio 1" },
        { "k.split2", "Split 2", "Taglio 2" },
        { "k.cross", "Cross", "Incrocio" },
        { "k.diffusion", "Diffusion", "Diffusione" },
        { "k.headVolume", "Volume", "Volume" },

        // toggles and buttons
        { "t.on", "On", "On" },
        { "t.mute", "Mute", "Muto" },
        { "t.phaseL", "Phase L", "Fase S" },
        { "t.phaseR", "Phase R", "Fase D" },
        { "t.freeze", "Freeze", "Congela" },
        { "t.snap", "Snap", "Griglia" },
        { "t.reverse", "Reverse", "Al contrario" },
        { "t.tap", "Tap", "Tap" },
        { "t.head1", "Head 1", "Testina 1" },
        { "t.head2", "Head 2", "Testina 2" },
        { "t.head3", "Head 3", "Testina 3" },
        { "t.head4", "Head 4", "Testina 4" },
        { "t.modOn", "Modulation", "Modulazione" },
        { "t.modMono", "Mono modulation", "Modulazione mono" },

        // choice captions
        { "c.engine", "Engine", "Motore" },
        { "c.sync", "Sync", "Sync" },
        { "c.character", "Character", "Carattere" },
        { "c.filter", "Filter", "Filtro" },
        { "c.fbSource", "Feedback from", "Feedback da" },
        { "c.record", "Record head", "Testina di registrazione" },
        { "choice.Short", "Short", "Corta" },
        { "choice.Long", "Long", "Lunga" },

        // choice items
        { "choice.Single", "Single", "Singolo" },
        { "choice.Ping-pong", "Ping-pong", "Ping-pong" },
        { "choice.Multi-tap", "Multi-tap", "Multi-tap" },
        { "choice.Multiband", "Multiband", "Multibanda" },
        { "choice.Tape Echo", "Tape Echo", "Eco a nastro" },
        { "choice.Drum Echo", "Drum Echo", "Eco a tamburo" },
        { "choice.Diffuse", "Diffuse", "Diffuso" },
        { "choice.Oil Can", "Oil Can", "Disco a olio" },
        { "choice.Digital", "Digital", "Digitale" },
        { "choice.Analog Drive", "Analog Drive", "Analog drive" },
        { "choice.Analog BBD", "Analog BBD", "Analog BBD" },
        { "choice.Tape Tone", "Tape Tone", "Timbro nastro" },
        { "choice.LoFi", "LoFi", "LoFi" },
        { "choice.LP", "LP", "PB" },
        { "choice.HP", "HP", "PA" },
        { "choice.BP", "BP", "PBd" },
        { "choice.Tap 1", "Tap 1", "Tap 1" },
        { "choice.Tap 2", "Tap 2", "Tap 2" },
        { "choice.Tap 3", "Tap 3", "Tap 3" },
        { "choice.Tap 4", "Tap 4", "Tap 4" },
        { "choice.Tap 5", "Tap 5", "Tap 5" },
        { "choice.Tap 6", "Tap 6", "Tap 6" },
        { "choice.Feedback tap", "Feedback tap", "Tap di feedback" },

        // meters
        { "m.in", "IN", "IN" },
        { "m.out", "OUT", "OUT" },
        { "m.duck", "DUCK", "DUCK" },
    };
} // namespace

void registerStrings()
{
    core::Translations::get().registerStrings (kStrings, std::size (kStrings));
    util::registerSyncStrings();
}
} // namespace ofx::delay