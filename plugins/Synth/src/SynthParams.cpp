#include "SynthParams.h"

#include <ofx/core/ParamHelpers.h>

#include <cmath>

namespace ofx::synth
{
namespace
{
    using juce::String;
    using juce::StringArray;

    enum class Format { Percent, BiPercent, Db, Hz, Ms, Seconds, Int, Plain, Degrees, Cents, Pan, Ratio, LevelDb };

    struct Builder
    {
        juce::AudioProcessorValueTreeState::ParameterLayout* layout = nullptr;
        std::array<String, kNumParams> ids;

        void toggle (int i, const String& id, const String& name, bool def)
        {
            ids[(size_t) i] = id;
            if (layout != nullptr)
                layout->add (core::makeBool (id.toRawUTF8(), name.toRawUTF8(), def));
        }
        void choice (int i, const String& id, const String& name, const StringArray& items, int def)
        {
            ids[(size_t) i] = id;
            if (layout != nullptr)
                layout->add (core::makeChoice (id.toRawUTF8(), name.toRawUTF8(), items, def));
        }
        void value (int i, const String& id, const String& name, juce::NormalisableRange<float> range, float def, Format f)
        {
            ids[(size_t) i] = id;
            if (layout == nullptr)
                return;
            core::TextFn text;
            core::ParseFn parse = [] (const String& t) { return t.getFloatValue(); };
            switch (f)
            {
                case Format::Percent:
                case Format::BiPercent:
                    text = [] (float v, int) { return String (juce::roundToInt (100.0f * v)) + " %"; };
                    parse = [] (const String& t) { return 0.01f * t.getFloatValue(); };
                    break;
                case Format::Db: text = [] (float v, int) { return String (v, 1) + " dB"; }; break;
                case Format::LevelDb:
                    text = [] (float v, int) { return v <= -59.9f ? String ("Off") : String (v, 1) + " dB"; };
                    parse = [] (const String& t) { return t.startsWithIgnoreCase ("off") ? -60.0f : t.getFloatValue(); };
                    break;
                case Format::Hz:
                    text = [] (float v, int)
                    {
                        if (v >= 1000.0f)
                            return String (v / 1000.0f, 2) + " kHz";
                        return String (v, v >= 100.0f ? 0 : 2) + " Hz";
                    };
                    parse = [] (const String& t) { return core::parseFrequency (t); };
                    break;
                case Format::Ms:
                    text = [] (float v, int)
                    {
                        if (v >= 1000.0f)
                            return String (v / 1000.0f, 2) + " s";
                        return String (v, v >= 100.0f ? 0 : 1) + " ms";
                    };
                    parse = [] (const String& t) { return core::parseMilliseconds (t); };
                    break;
                case Format::Seconds: text = [] (float v, int) { return String (v, 2) + " s"; }; break;
                case Format::Int: text = [] (float v, int) { return String (juce::roundToInt (v)); }; break;
                case Format::Plain: text = [] (float v, int) { return String (v, 2); }; break;
                case Format::Degrees: text = [] (float v, int) { return String (juce::roundToInt (v)) + " deg"; }; break;
                case Format::Cents: text = [] (float v, int) { return String (v, 1) + " ct"; }; break;
                case Format::Pan:
                    text = [] (float v, int)
                    {
                        const int p = juce::roundToInt (100.0f * v);
                        return p == 0 ? String ("C") : (p < 0 ? "L " + String (-p) : "R " + String (p));
                    };
                    parse = [] (const String& t)
                    {
                        const auto s = t.trim().toUpperCase();
                        if (s.startsWithChar ('C'))
                            return 0.0f;
                        const float v = 0.01f * s.retainCharacters ("0123456789.-").getFloatValue();
                        return s.startsWithChar ('L') ? -v : v;
                    };
                    break;
                case Format::Ratio: text = [] (float v, int) { return String (v, 1) + ":1"; }; break;
            }
            layout->add (core::makeFloat (id.toRawUTF8(), name.toRawUTF8(), range, def, {}, 2, text, parse));
        }

        void percent (int i, const String& id, const String& name, float def) { value (i, id, name, { 0.0f, 1.0f }, def, Format::Percent); }
        void bipolar (int i, const String& id, const String& name, float def) { value (i, id, name, { -1.0f, 1.0f }, def, Format::BiPercent); }
        void integer (int i, const String& id, const String& name, int lo, int hi, int def)
        {
            value (i, id, name, { (float) lo, (float) hi, 1.0f }, (float) def, Format::Int);
        }
        void log (int i, const String& id, const String& name, float lo, float hi, float def, Format f)
        {
            value (i, id, name, core::logRange (lo, hi), def, f);
        }
        /** 0..hi with most of the travel on the short values. */
        void time (int i, const String& id, const String& name, float hi, float def)
        {
            value (i, id, name, { 0.0f, hi, 0.0f, 0.25f }, def, Format::Ms);
        }
    };

    void build (Builder& b)
    {
        const StringArray routes { "Filter 1", "Filter 2", "Both filters", "Direct" };
        const StringArray divisions { "1/64", "1/32", "1/16", "1/8", "1/4", "1/2", "1 bar", "2 bars", "4 bars", "8 bars" };
        const StringArray modifiers { "Straight", "Dotted", "Triplet" };

        b.value (pVolume, "volume", "Volume", { -60.0f, 6.0f, 0.1f }, 0.0f, Format::Db);
        b.integer (pVoices, "voices", "Voices", 1, kMaxVoices, 8);
        b.choice (pMode, "mode", "Voice mode", { "Poly", "Mono", "Legato" }, vmPoly);
        b.choice (pPriority, "priority", "Note priority", { "Last", "Lowest", "Highest" }, prLast);
        b.time (pGlide, "glide", "Glide time", 4000.0f, 0.0f);
        b.choice (pGlideMode, "glide_mode", "Glide mode", { "Always", "Legato only" }, 0);
        b.integer (pUnison, "unison", "Unison", 1, kMaxUnison, 1);
        b.percent (pDetune, "detune", "Unison detune", 0.2f);
        b.percent (pUniWidth, "uni_width", "Unison width", 0.6f);
        b.integer (pBendRange, "bend_range", "Pitch bend range", 0, 48, 2);
        b.value (pTune, "tune", "Master tune", { -100.0f, 100.0f, 0.1f }, 0.0f, Format::Cents);
        b.choice (pVelCurve, "vel_curve", "Velocity curve", { "Linear", "Soft", "Hard" }, 0);
        b.percent (pVelAmount, "vel_amount", "Velocity to volume", 0.6f);
        StringArray channels { "Omni" };
        for (int c = 1; c <= 16; ++c)
            channels.add (String (c));
        b.choice (pChannel, "midi_channel", "MIDI channel", channels, 0);
        b.value (pInputLevel, "input_level", "Input level", { -60.0f, 12.0f, 0.1f }, -60.0f, Format::LevelDb);
        b.toggle (pInputFilter, "input_filter", "Input through filter 1", false);
        b.choice (pRouting, "routing", "Filter routing", { "Serial", "Parallel", "Per source" }, rSerial);

        b.toggle (pSync, "sync", "Hard sync 2 to 1", false);
        b.percent (pFm21, "fm21", "FM 2 to 1", 0.0f);
        b.percent (pFm31, "fm31", "FM 3 to 1", 0.0f);
        b.percent (pRing, "ring", "Ring 1 x 2", 0.0f);

        b.toggle (pSubOn, "sub_on", "Sub on", false);
        b.choice (pSubWave, "sub_wave", "Sub wave", { "Sine", "Triangle", "Square" }, 0);
        b.choice (pSubOctave, "sub_octave", "Sub octave", { "-1 oct", "-2 oct" }, 0);
        b.percent (pSubLevel, "sub_level", "Sub level", 0.6f);
        b.choice (pSubRoute, "sub_route", "Sub route", routes, toFilter1);
        b.toggle (pNoiseOn, "noise_on", "Noise on", false);
        b.choice (pNoiseType, "noise_type", "Noise type", { "White", "Pink", "Coloured" }, 0);
        b.percent (pNoiseColour, "noise_colour", "Noise colour", 0.5f);
        b.percent (pNoiseLevel, "noise_level", "Noise level", 0.3f);
        b.choice (pNoiseRoute, "noise_route", "Noise route", routes, toFilter1);
        b.toggle (pStringOn, "string_on", "String on", false);
        b.integer (pStringOctave, "string_octave", "String octave", -2, 2, 0);
        b.value (pStringDecay, "string_decay", "String decay", { 0.1f, 12.0f, 0.0f, 0.4f }, 3.0f, Format::Seconds);
        b.percent (pStringBright, "string_bright", "String brightness", 0.6f);
        b.value (pStringPos, "string_pos", "String pick position", { 0.02f, 0.5f }, 0.13f, Format::Percent);
        b.percent (pStringLevel, "string_level", "String level", 0.8f);
        b.choice (pStringRoute, "string_route", "String route", routes, toFilter1);

        const StringArray waves { "Sine", "Triangle", "Saw", "Pulse", "Organ", "FM bell", "Vocal", "Table sweep",
                                  "Table digital", "Table hollow", "Super saw", "Pitched noise" };
        for (int n = 0; n < kOscCount; ++n)
        {
            const String id = "osc" + String (n + 1) + "_", name = "Osc " + String (n + 1) + " ";
            b.toggle (osc (n, oOn), id + "on", name + "on", n == 0);
            b.choice (osc (n, oWave), id + "wave", name + "wave", waves, wSaw);
            b.percent (osc (n, oShape), id + "shape", name + "shape", 0.0f);
            b.integer (osc (n, oOctave), id + "octave", name + "octave", -3, 3, 0);
            b.integer (osc (n, oSemi), id + "semi", name + "semitones", -12, 12, 0);
            b.value (osc (n, oFine), id + "fine", name + "fine", { -100.0f, 100.0f, 0.1f }, 0.0f, Format::Cents);
            b.percent (osc (n, oLevel), id + "level", name + "level", 0.8f);
            b.value (osc (n, oPan), id + "pan", name + "pan", { -1.0f, 1.0f, 0.01f }, 0.0f, Format::Pan);
            b.value (osc (n, oPhase), id + "phase", name + "phase", { 0.0f, 360.0f, 1.0f }, 0.0f, Format::Degrees);
            b.toggle (osc (n, oRetrig), id + "retrig", name + "retrigger", true);
            b.toggle (osc (n, oKeytrack), id + "keytrack", name + "key tracking", true);
            b.choice (osc (n, oRoute), id + "route", name + "route", routes, toFilter1);
        }

        const StringArray types { "Low-pass 12", "Low-pass 24", "High-pass 12", "High-pass 24", "Band-pass", "Notch",
                                  "Comb", "Formant", "Ladder" };
        for (int n = 0; n < kFilterCount; ++n)
        {
            const String id = "filter" + String (n + 1) + "_", name = "Filter " + String (n + 1) + " ";
            b.toggle (filter (n, fOn), id + "on", name + "on", n == 0);
            b.choice (filter (n, fType), id + "type", name + "type", types, n == 0 ? ftLp24 : ftHp12);
            b.log (filter (n, fCutoff), id + "cutoff", name + "cutoff", 20.0f, 20000.0f, n == 0 ? 8000.0f : 100.0f, Format::Hz);
            b.percent (filter (n, fReso), id + "reso", name + "resonance", 0.15f);
            b.percent (filter (n, fDrive), id + "drive", name + "drive", 0.0f);
            b.bipolar (filter (n, fKey), id + "key", name + "key tracking", 0.0f);
            b.bipolar (filter (n, fEnv), id + "env", name + "envelope amount", 0.0f);
        }

        for (int n = 0; n < kEnvCount; ++n)
        {
            const String id = "env" + String (n + 1) + "_", name = n == 0 ? String ("Amp env ") : "Env " + String (n + 1) + " ";
            b.time (env (n, eDelay), id + "delay", name + "delay", 4000.0f, 0.0f);
            b.time (env (n, eAttack), id + "attack", name + "attack", 10000.0f, n == 0 ? 2.0f : 5.0f);
            b.time (env (n, eHold), id + "hold", name + "hold", 4000.0f, 0.0f);
            b.time (env (n, eDecay), id + "decay", name + "decay", 10000.0f, 400.0f);
            b.percent (env (n, eSustain), id + "sustain", name + "sustain", n == 0 ? 0.8f : 0.0f);
            b.time (env (n, eRelease), id + "release", name + "release", 10000.0f, n == 0 ? 150.0f : 300.0f);
            b.bipolar (env (n, eCurve), id + "curve", name + "curve", 0.5f);
        }

        for (int n = 0; n < kLfoCount; ++n)
        {
            const String id = "lfo" + String (n + 1) + "_", name = "LFO " + String (n + 1) + " ";
            b.choice (lfo (n, lWave), id + "wave", name + "wave",
                      { "Sine", "Triangle", "Saw up", "Saw down", "Square", "Sample & hold", "Smooth random" }, 0);
            b.toggle (lfo (n, lSync), id + "sync", name + "sync", false);
            b.log (lfo (n, lRate), id + "rate", name + "rate", 0.02f, 40.0f, n == 0 ? 5.0f : 1.0f, Format::Hz);
            b.choice (lfo (n, lDiv), id + "division", name + "division", divisions, 4);
            b.choice (lfo (n, lMod), id + "modifier", name + "modifier", modifiers, 0);
            b.time (lfo (n, lFade), id + "fade", name + "fade in", 8000.0f, 0.0f);
            b.toggle (lfo (n, lOneShot), id + "oneshot", name + "one shot", false);
            b.toggle (lfo (n, lPerVoice), id + "pervoice", name + "per voice", n < 2);
        }

        const StringArray sources { "None", "LFO 1", "LFO 2", "LFO 3", "LFO 4", "Amp env", "Env 2", "Env 3", "Velocity",
                                    "Key", "Mod wheel", "Aftertouch", "Pitch bend", "Random", "Macro 1", "Macro 2",
                                    "Macro 3", "Macro 4" };
        const StringArray dests { "None", "Pitch", "Osc 1 pitch", "Osc 2 pitch", "Osc 3 pitch", "Osc 1 shape",
                                  "Osc 2 shape", "Osc 3 shape", "Osc 1 level", "Osc 2 level", "Osc 3 level",
                                  "Osc 1 pan", "Osc 2 pan", "Osc 3 pan", "FM 2 to 1", "FM 3 to 1", "Ring", "Sub level",
                                  "Noise level", "String level", "Filter 1 cutoff", "Filter 1 resonance",
                                  "Filter 1 drive", "Filter 2 cutoff", "Filter 2 resonance", "Filter 2 drive",
                                  "Volume", "Pan", "Unison detune", "LFO 1 rate", "LFO 2 rate", "LFO 3 rate",
                                  "LFO 4 rate", "Drive amount", "Chorus depth", "Phaser depth", "Delay mix",
                                  "Delay feedback", "Reverb mix", "Rotary mix" };
        jassert (sources.size() == kNumSources && dests.size() == kNumDests);
        for (int n = 0; n < kMatrixSlots; ++n)
        {
            const String id = "mod" + String (n + 1) + "_", name = "Mod " + String (n + 1) + " ";
            b.choice (matrix (n, mSource), id + "source", name + "source", sources, sNone);
            b.choice (matrix (n, mDest), id + "dest", name + "destination", dests, dNone);
            b.bipolar (matrix (n, mAmount), id + "amount", name + "amount", 0.0f);
            b.choice (matrix (n, mVia), id + "via", name + "via", sources, sNone);
        }
        for (int n = 0; n < kMacroCount; ++n)
            b.percent (pMacro + n, "macro" + String (n + 1), "Macro " + String (n + 1), 0.0f);

        b.toggle (pArpOn, "arp_on", "Arpeggiator on", false);
        b.choice (pArpMode, "arp_mode", "Arp mode", { "Up", "Down", "Up and down", "Random", "As played", "Chord" }, arpUp);
        b.integer (pArpOctaves, "arp_octaves", "Arp octaves", 1, 4, 1);
        b.choice (pArpRate, "arp_rate", "Arp rate", divisions, 2);
        b.choice (pArpMod, "arp_modifier", "Arp modifier", modifiers, 0);
        b.value (pArpGate, "arp_gate", "Arp gate", { 0.05f, 1.0f }, 0.6f, Format::Percent);
        b.value (pArpSwing, "arp_swing", "Arp swing", { 0.0f, 0.75f }, 0.0f, Format::Percent);
        b.toggle (pArpLatch, "arp_latch", "Arp latch", false);
        b.integer (pArpLength, "arp_length", "Arp steps", 1, kArpSteps, 16);
        for (int s = 0; s < kArpSteps; ++s)
        {
            b.choice (pArpStep + s, "arp_step" + String (s + 1), "Arp step " + String (s + 1), { "Rest", "Note", "Tie" }, stepNote);
            b.percent (pArpVel + s, "arp_vel" + String (s + 1), "Arp step " + String (s + 1) + " velocity", 0.8f);
        }

        b.toggle (pDriveOn, "drive_on", "Drive on", false);
        b.choice (pDriveType, "drive_type", "Drive type", { "Soft", "Hard", "Fold", "Asymmetric" }, 0);
        b.percent (pDriveAmount, "drive_amount", "Drive amount", 0.3f);
        b.percent (pDriveTone, "drive_tone", "Drive tone", 0.6f);
        b.percent (pDriveMix, "drive_mix", "Drive mix", 1.0f);
        b.toggle (pEqOn, "eq_on", "EQ on", false);
        b.value (pEqLow, "eq_low", "EQ low", { -15.0f, 15.0f, 0.1f }, 0.0f, Format::Db);
        b.value (pEqMid, "eq_mid", "EQ mid", { -15.0f, 15.0f, 0.1f }, 0.0f, Format::Db);
        b.log (pEqFreq, "eq_freq", "EQ mid frequency", 100.0f, 8000.0f, 1000.0f, Format::Hz);
        b.value (pEqHigh, "eq_high", "EQ high", { -15.0f, 15.0f, 0.1f }, 0.0f, Format::Db);
        b.toggle (pChorusOn, "chorus_on", "Chorus on", false);
        b.choice (pChorusMode, "chorus_mode", "Chorus mode", { "Chorus", "Ensemble" }, 0);
        b.log (pChorusRate, "chorus_rate", "Chorus rate", 0.05f, 8.0f, 0.6f, Format::Hz);
        b.percent (pChorusDepth, "chorus_depth", "Chorus depth", 0.5f);
        b.percent (pChorusMix, "chorus_mix", "Chorus mix", 0.5f);
        b.toggle (pPhaserOn, "phaser_on", "Phaser on", false);
        b.log (pPhaserRate, "phaser_rate", "Phaser rate", 0.02f, 8.0f, 0.4f, Format::Hz);
        b.percent (pPhaserDepth, "phaser_depth", "Phaser depth", 0.7f);
        b.percent (pPhaserFeedback, "phaser_feedback", "Phaser feedback", 0.4f);
        b.percent (pPhaserMix, "phaser_mix", "Phaser mix", 0.5f);
        b.toggle (pFlangerOn, "flanger_on", "Flanger on", false);
        b.log (pFlangerRate, "flanger_rate", "Flanger rate", 0.02f, 8.0f, 0.25f, Format::Hz);
        b.percent (pFlangerDepth, "flanger_depth", "Flanger depth", 0.6f);
        b.percent (pFlangerFeedback, "flanger_feedback", "Flanger feedback", 0.5f);
        b.percent (pFlangerMix, "flanger_mix", "Flanger mix", 0.5f);
        b.toggle (pTremOn, "trem_on", "Tremolo on", false);
        b.choice (pTremMode, "trem_mode", "Tremolo mode", { "Tremolo", "Auto pan" }, 0);
        b.toggle (pTremSync, "trem_sync", "Tremolo sync", false);
        b.log (pTremRate, "trem_rate", "Tremolo rate", 0.1f, 20.0f, 5.0f, Format::Hz);
        b.choice (pTremDiv, "trem_division", "Tremolo division", divisions, 3);
        b.percent (pTremDepth, "trem_depth", "Tremolo depth", 0.5f);
        b.toggle (pRotaryOn, "rotary_on", "Rotary on", false);
        b.choice (pRotarySpeed, "rotary_speed", "Rotary speed", { "Slow", "Fast", "Brake" }, 0);
        b.percent (pRotaryBalance, "rotary_balance", "Rotary horn balance", 0.5f);
        b.percent (pRotaryDrive, "rotary_drive", "Rotary drive", 0.15f);
        b.percent (pRotaryMix, "rotary_mix", "Rotary mix", 1.0f);
        b.toggle (pDelayOn, "delay_on", "Delay on", false);
        b.toggle (pDelaySync, "delay_sync", "Delay sync", true);
        b.log (pDelayTime, "delay_time", "Delay time", 1.0f, 2000.0f, 350.0f, Format::Ms);
        b.choice (pDelayDiv, "delay_division", "Delay division", divisions, 3);
        b.choice (pDelayMod, "delay_modifier", "Delay modifier", modifiers, 1);
        b.value (pDelayFeedback, "delay_feedback", "Delay feedback", { 0.0f, 0.95f }, 0.35f, Format::Percent);
        b.toggle (pDelayPingPong, "delay_pingpong", "Delay ping-pong", true);
        b.percent (pDelayDamp, "delay_damp", "Delay damping", 0.35f);
        b.percent (pDelayMix, "delay_mix", "Delay mix", 0.3f);
        b.toggle (pReverbOn, "reverb_on", "Reverb on", false);
        b.percent (pReverbSize, "reverb_size", "Reverb size", 0.6f);
        b.value (pReverbDecay, "reverb_decay", "Reverb decay", { 0.2f, 12.0f, 0.0f, 0.4f }, 2.2f, Format::Seconds);
        b.percent (pReverbDamp, "reverb_damp", "Reverb damping", 0.5f);
        b.value (pReverbPre, "reverb_predelay", "Reverb pre-delay", { 0.0f, 200.0f, 0.1f }, 15.0f, Format::Ms);
        b.percent (pReverbMix, "reverb_mix", "Reverb mix", 0.25f);
        b.toggle (pCompOn, "comp_on", "Compressor on", false);
        b.value (pCompThreshold, "comp_threshold", "Compressor threshold", { -48.0f, 0.0f, 0.1f }, -18.0f, Format::Db);
        b.value (pCompRatio, "comp_ratio", "Compressor ratio", { 1.0f, 20.0f, 0.0f, 0.4f }, 3.0f, Format::Ratio);
        b.log (pCompAttack, "comp_attack", "Compressor attack", 0.2f, 100.0f, 8.0f, Format::Ms);
        b.log (pCompRelease, "comp_release", "Compressor release", 10.0f, 1000.0f, 120.0f, Format::Ms);
        b.value (pCompMakeup, "comp_makeup", "Compressor make-up", { 0.0f, 24.0f, 0.1f }, 0.0f, Format::Db);
        b.toggle (pWidthOn, "width_on", "Width on", false);
        b.value (pWidthAmount, "width_amount", "Width", { 0.0f, 2.0f }, 1.0f, Format::Percent);
        b.toggle (pLimiterOn, "limiter_on", "Limiter on", true);
        b.value (pLimiterCeiling, "limiter_ceiling", "Limiter ceiling", { -12.0f, 0.0f, 0.1f }, -1.0f, Format::Db);

        const StringArray effects { "Drive", "EQ", "Chorus", "Phaser", "Flanger", "Tremolo", "Rotary", "Delay", "Reverb",
                                    "Compressor", "Width" };
        static constexpr int order[kNumFx] = { fxDrive, fxEq, fxPhaser, fxFlanger, fxChorus, fxTremolo, fxRotary,
                                               fxComp, fxDelay, fxReverb, fxWidth };
        for (int n = 0; n < kNumFx; ++n)
            b.choice (pFxOrder + n, "fx_order" + String (n + 1), "Effect slot " + String (n + 1), effects, order[n]);
    }
} // namespace

const std::array<juce::String, kNumParams>& paramIds()
{
    static const auto ids = []
    {
        Builder b;
        build (b);
        return b.ids;
    }();
    return ids;
}

const juce::String& paramId (int index) { return paramIds()[(size_t) index]; }

juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    Builder b;
    b.layout = &layout;
    build (b);
    return layout;
}
} // namespace ofx::synth
