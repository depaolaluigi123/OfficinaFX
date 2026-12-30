#include "FeedbackProcessor.h"

#include "FeedbackEditor.h"
#include "FeedbackPresets.h"

#include <ofx/dsp/Math.h>

namespace ofx::feedback
{
using namespace core;

juce::AudioProcessor::BusesProperties FeedbackProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout FeedbackProcessor::createLayout()
{
    namespace i = ids;
    APVTS::ParameterLayout l;
    auto add = [&l] (const char* id, const char* name, juce::NormalisableRange<float> range, float def, int decimals, const char* unit)
    {
        const juce::String u (unit);
        l.add (makeFloat (id, name, range, def, {}, decimals, [decimals, u] (float v, int) { return juce::String (v, decimals) + " " + u; }));
    };
    l.add (makeChoice (i::engine, "Engine", { "Tone", "String" }, kTone));
    l.add (makeChoice (i::harmonic, "Harmonic", { "Unison", "Octave", "Fifth", "Two octaves", "Auto" }, kUnison));
    add (i::onset, "Onset time", logRange (50.0f, 3000.0f), 300.0f, 0, "ms");
    add (i::swell, "Swell time", logRange (50.0f, 3000.0f), 400.0f, 0, "ms");
    add (i::decay, "Decay time", logRange (20.0f, 3000.0f), 100.0f, 0, "ms");
    add (i::amount, "Amount", linearRange (0.0f, 100.0f, 0.1f), 50.0f, 0, "%");
    add (i::sensitivity, "Sensitivity", linearRange (0.0f, 100.0f, 0.1f), 50.0f, 0, "%");
    add (i::vibRate, "Vibrato rate", logRange (0.5f, 10.0f), 5.5f, 1, "Hz");
    add (i::vibDepth, "Vibrato depth", linearRange (0.0f, 100.0f, 1.0f), 0.0f, 0, "ct");
    l.add (makeBool (i::driveOn, "Drive and tone on", true));
    add (i::drive, "Drive", linearRange (0.0f, 100.0f, 0.1f), 40.0f, 0, "%");
    add (i::tone, "Tone", linearRange (0.0f, 100.0f, 0.1f), 60.0f, 0, "%");
    add (i::fbTone, "Feedback tone", logRange (500.0f, 12000.0f), 12000.0f, 0, "Hz");
    l.add (makeBool (i::hold, "Hold", false));
    l.add (makeChoice (i::range, "Instrument range", { "Guitar", "Bass", "Wide" }, kWide));
    add (i::mix, "Mix", linearRange (0.0f, 100.0f, 0.1f), 100.0f, 0, "%");
    add (i::output, "Output gain", linearRange (-24.0f, 12.0f, 0.1f), 0.0f, 1, "dB");
    return l;
}

FeedbackProcessor::FeedbackProcessor()
    : OfxProcessor (makeBuses(), "Feedback", createLayout()),
      presets (apvts, "Feedback", makeFactoryPresets())
{
    registerStrings();
}

juce::AudioProcessorEditor* FeedbackProcessor::createEditor()
{
    return new FeedbackEditor (*this);
}

void FeedbackProcessor::prepareDsp (double newRate, int)
{
    sampleRate = newRate;
    untilHistory = 0;
    engine.prepare (sampleRate);
    setLatencySamples (0);
}

void FeedbackProcessor::onHostReset() noexcept
{
    engine.reset();
}

void FeedbackProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    if (n == 0 || buffer.getNumChannels() < 2)
        return;
    namespace i = ids;
    auto get = [this] (const char* id) { return (double) apvts.getRawParameterValue (id)->load(); };
    Params p;
    p.engine = (int) std::lround (get (i::engine));
    p.harmonic = (int) std::lround (get (i::harmonic));
    p.range = (int) std::lround (get (i::range));
    p.onsetSeconds = get (i::onset) * 0.001;
    p.swellSeconds = get (i::swell) * 0.001;
    p.decaySeconds = get (i::decay) * 0.001;
    p.amount = get (i::amount) * 0.01;
    p.sensitivity = get (i::sensitivity) * 0.01;
    p.vibRate = get (i::vibRate);
    p.vibCents = get (i::vibDepth);
    p.driveOn = get (i::driveOn) > 0.5;
    p.drive = get (i::drive) * 0.01;
    p.toneHz = 1000.0 * std::pow (14.0, get (i::tone) * 0.01);
    p.fbToneHz = get (i::fbTone);
    p.hold = get (i::hold) > 0.5;
    p.mix = get (i::mix) * 0.01;
    p.outGain = dsp::dbToGain (get (i::output));
    p.mono = isMonoOn();

    using dsp::gainToDb;
    meters.holdMax (kMeterInL, (float) gainToDb (buffer.getMagnitude (0, 0, n)));
    meters.holdMax (kMeterInR, (float) gainToDb (buffer.getMagnitude (1, 0, n)));
    const int step = std::max (1, (int) (sampleRate / kHistoryHz));
    for (int pos = 0; pos < n;)
    {
        if (untilHistory <= 0)
            untilHistory = step;
        const int m = std::min (n - pos, untilHistory);
        engine.process (p, buffer.getWritePointer (0) + pos, buffer.getWritePointer (1) + pos, m);
        pos += m;
        untilHistory -= m;
        if (untilHistory == 0)
        {
            const int w = written.load();
            trail[(size_t) w].store ((float) engine.growth());
            written.store ((w + 1) % kHistory);
        }
    }
    meters.holdMax (kMeterOutL, (float) gainToDb (buffer.getMagnitude (0, 0, n)));
    meters.holdMax (kMeterOutR, (float) gainToDb (buffer.getMagnitude (1, 0, n)));
    noteHz.store ((float) engine.noteHz());
    howlHz.store ((float) engine.howlHz());
    growth.store ((float) engine.growth());
}
} // namespace ofx::feedback
