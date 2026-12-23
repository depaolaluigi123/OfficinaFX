#include "VinylSimProcessor.h"

#include "VinylSimEditor.h"
#include <ofx/dsp/Math.h>
#include "VinylSimIds.h"
#include "VinylSimPresets.h"
#include "VinylSimStrings.h"

namespace ofx::vinylsim
{
using namespace core;

namespace
{
    bool isLevelOff (float db) noexcept { return db < 0.5f * (kLevelOffDb + kLevelMinDb); }
    enum P { Turntable, Cartridge, Generation, Noise, Crackle, Clicks, ClicksDensity, Scratches, ScratchRate, Hum,
             HumFreq, WowRate, WowDepth, FlutterRate, FlutterDepth, Arm, PhaseDist, PdLow, PdHigh, Riaa, Amp,
             Needle, Cable, Duck, Stop, Drive, Mix, OutGain, Monitor, kCount };
    const char* const kIds[kCount] = { ids::turntable, ids::cartridge, ids::generation, ids::noise, ids::crackle,
        ids::clicks, ids::clicksDensity, ids::scratches, ids::scratchRate, ids::hum, ids::humFreq, ids::wowRate,
        ids::wowDepth, ids::flutterRate, ids::flutterDepth, ids::armPosition, ids::phaseDistortion, ids::pdLowCut,
        ids::pdHighCut, ids::riaaStage, ids::ampQuality, ids::needleQuality, ids::cableQuality, ids::duckNoise,
        ids::stopEffect, ids::drive, ids::mix, ids::outGain, ids::monitor };
} // namespace

juce::AudioProcessor::BusesProperties VinylSimProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout VinylSimProcessor::createLayout()
{
    APVTS::ParameterLayout l;
    auto pct = [&] (const char* id, const char* name, float def) {
        l.add (makeFloat (id, name, linearRange (0.0f, 100.0f, 0.1f), def, "%", 0));
    };
    // Levels of the synthesised sounds. Knob 0 % = -inf dB (off), 1 % = -99 dB, 100 % = 0 dB (the loudest);
    // linear in dB between 1 % and 100 %, in 0.1 dB steps.
    auto level = [&] (const char* id, const char* name) {
        const juce::NormalisableRange<float> range (
            kLevelOffDb, 0.0f,
            [] (float, float, float x) {
                if (x < 0.005f) return kLevelOffDb;
                return kLevelMinDb - kLevelMinDb * juce::jlimit (0.0f, 1.0f, (x - 0.01f) / 0.99f);
            },
            [] (float, float, float v) {
                if (isLevelOff (v)) return 0.0f;
                return 0.01f + 0.99f * (juce::jlimit (kLevelMinDb, 0.0f, v) - kLevelMinDb) / -kLevelMinDb;
            },
            [] (float, float, float v) {
                if (isLevelOff (v)) return kLevelOffDb;
                return std::round (juce::jlimit (kLevelMinDb, 0.0f, v) * 10.0f) / 10.0f;
            });
        l.add (makeFloat (id, name, range, kLevelOffDb, "dB", 1,
                          [] (float v, int) { return isLevelOff (v) ? juce::String ("-inf dB") : juce::String (v, 1) + " dB"; },
                          [] (const juce::String& t) {
                              return t.containsIgnoreCase ("inf") || t.containsIgnoreCase ("off") ? kLevelOffDb : t.getFloatValue();
                          }));
    };
    l.add (makeChoice (ids::turntable, "Turntable", { "Modern", "Vintage", "Old" }, 0));
    l.add (makeChoice (ids::cartridge, "Cartridge", { "Bright", "Neutral", "Warm" }, 1));
    l.add (makeFloat (ids::generation, "Generation", linearRange (0.0f, 3.0f, 1.0f), 0.0f, "", 0));
    level (ids::noise, "Noise");
    level (ids::crackle, "Crackle");
    level (ids::clicks, "Clicks");
    pct (ids::clicksDensity, "Clicks Density", 30.0f);
    level (ids::scratches, "Scratches");
    l.add (makeFloat (ids::scratchRate, "Scratch Rate", linearRange (0.1f, 3.0f, 0.01f), 0.55f, "Hz", 2));
    level (ids::hum, "Hum");
    l.add (makeChoice (ids::humFreq, "Hum Frequency", { "50 Hz", "60 Hz" }, 0));
    l.add (makeFloat (ids::wowRate, "Wow Rate", linearRange (0.1f, 3.0f, 0.01f), 0.6f, "Hz", 2));
    pct (ids::wowDepth, "Wow Depth", 0.0f);
    l.add (makeFloat (ids::flutterRate, "Flutter Rate", linearRange (3.0f, 25.0f, 0.1f), 9.0f, "Hz", 1));
    pct (ids::flutterDepth, "Flutter Depth", 0.0f);
    pct (ids::armPosition, "Arm Position", 0.0f);
    pct (ids::phaseDistortion, "Phase Distortion", 0.0f);
    l.add (makeFloat (ids::pdLowCut, "PD Low Cut", logRange (20.0f, 2000.0f), 200.0f, "Hz", 0, [] (float v, int) { return formatFrequency (v); }, [] (const juce::String& t) { return parseFrequency (t); }));
    l.add (makeFloat (ids::pdHighCut, "PD High Cut", logRange (500.0f, 16000.0f), 4000.0f, "Hz", 0, [] (float v, int) { return formatFrequency (v); }, [] (const juce::String& t) { return parseFrequency (t); }));
    l.add (makeChoice (ids::riaaStage, "RIAA Stage", { "Off", "Simulated" }, 0));
    pct (ids::ampQuality, "Amp Quality", 100.0f);
    pct (ids::needleQuality, "Needle Quality", 100.0f);
    pct (ids::cableQuality, "Cable Quality", 100.0f);
    pct (ids::duckNoise, "Duck Noise", 0.0f);
    l.add (makeBool (ids::stopEffect, "Stop Effect", false));
    pct (ids::drive, "Drive", 0.0f);
    pct (ids::mix, "Mix", 100.0f);
    l.add (makeFloat (ids::outGain, "Output Gain", linearRange (-24.0f, 12.0f, 0.1f), 0.0f, "dB", 1));
    l.add (makeChoice (ids::monitor, "Monitor", { "Full", "Noise only" }, 0));
    return l;
}

VinylSimProcessor::VinylSimProcessor()
    : OfxProcessor (makeBuses(), "VinylSim", createLayout()),
      presets (apvts, "VinylSim", makeFactoryPresets())
{
    registerStrings();
    for (auto* id : kIds)
        raw.push_back (apvts.getRawParameterValue (id));
}

juce::AudioProcessorEditor* VinylSimProcessor::createEditor() { return new VinylSimEditor (*this); }

Params VinylSimProcessor::readParams() const
{
    auto v = [this] (int i) { return raw[(size_t) i]->load(); };
    // level controls in dB -> linear gain, 0 at Off
    auto g = [&v] (int i) { const float db = v (i); return isLevelOff (db) ? 0.0f : (float) dsp::dbToGain (db); };
    Params p;
    p.turntable = (int) v (Turntable);    p.cartridge = (int) v (Cartridge);   p.generation = v (Generation);
    p.noise = g (Noise);                  p.crackle = g (Crackle);             p.clicks = g (Clicks);
    p.clicksDensity = v (ClicksDensity);  p.scratches = g (Scratches);         p.scratchRate = v (ScratchRate);
    p.hum = g (Hum);                      p.humFreq = (int) v (HumFreq);       p.wowRate = v (WowRate);
    p.wowDepth = v (WowDepth);            p.flutterRate = v (FlutterRate);     p.flutterDepth = v (FlutterDepth);
    p.arm = v (Arm);                      p.phaseDist = v (PhaseDist);         p.pdLow = v (PdLow);
    p.pdHigh = v (PdHigh);                p.riaa = (int) v (Riaa);             p.amp = v (Amp);
    p.needle = v (Needle);                p.cable = v (Cable);                 p.duck = v (Duck);
    p.stop = v (Stop) > 0.5f;             p.drive = v (Drive);                 p.mix = v (Mix);
    p.outGainDb = v (OutGain);            p.monitor = (int) v (Monitor);
    return p;
}

void VinylSimProcessor::prepareDsp (double sampleRate, int)
{
    engine.prepare (sampleRate);
    setLatencySamples (Engine::kBase);
}

void VinylSimProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    if (n == 0 || buffer.getNumChannels() < 2)
        return;
    const auto p = readParams();
    float* l = buffer.getWritePointer (0);
    float* r = buffer.getWritePointer (1);
    if (isMonoOn())
        for (int i = 0; i < n; ++i)
            l[i] = r[i] = 0.5f * (l[i] + r[i]);
    engine.process (p, l, r, n);
    if (isMonoOn()) // noise sources are stereo: sum again so that the output is exactly mono
        for (int i = 0; i < n; ++i)
            l[i] = r[i] = 0.5f * (l[i] + r[i]);
    float pk[2] = { 0.0f, 0.0f };
    for (int i = 0; i < n; ++i)
    {
        pk[0] = std::max (pk[0], std::abs (l[i]));
        pk[1] = std::max (pk[1], std::abs (r[i]));
    }
    meters.holdMax (kMeterOutL, (float) dsp::gainToDb (pk[0]));
    meters.holdMax (kMeterOutR, (float) dsp::gainToDb (pk[1]));
}
} // namespace ofx::vinylsim
