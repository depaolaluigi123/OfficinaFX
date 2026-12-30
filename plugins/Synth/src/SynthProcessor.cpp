#include "SynthProcessor.h"

#include "SynthEditor.h"
#include "SynthPresets.h"
#include "SynthStrings.h"

#include <ofx/dsp/TempoSync.h>

namespace ofx::synth
{
juce::AudioProcessor::BusesProperties SynthProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

SynthProcessor::SynthProcessor()
    : OfxProcessor (makeBuses(), "Synth", createLayout()),
      presets (apvts, "Synth", makeFactoryPresets()),
      engine (std::make_unique<Engine>())
{
    registerStrings();
    for (int i = 0; i < kNumParams; ++i)
    {
        values[(size_t) i] = apvts.getRawParameterValue (paramId (i));
        jassert (values[(size_t) i] != nullptr);
    }
    events.resize (kMaxEvents);
}

double SynthProcessor::getTailLengthSeconds() const
{
    double tail = 0.001 * value (env (0, eRelease));
    if (value (pDelayOn) > 0.5f)
    {
        // until the echoes are 60 dB down; a synced delay is at most 4 s
        const double time = value (pDelaySync) > 0.5f ? 4.0 : 0.001 * value (pDelayTime);
        const double feedback = std::max (0.001f, value (pDelayFeedback));
        tail += std::min (30.0, time * (1.0 + std::log (0.001) / std::log (feedback)));
    }
    if (value (pReverbOn) > 0.5f)
        tail += value (pReverbDecay);
    return tail;
}

void SynthProcessor::keyFromEditor (int note, float velocity) noexcept
{
    // with no audio running the queue fills up: a key goes in only if its release will fit too
    if (velocity > 0.0f && keyFifo.getFreeSpace() < 2)
        return;
    int start1, size1, start2, size2;
    keyFifo.prepareToWrite (1, start1, size1, start2, size2);
    if (size1 < 1)
        return;
    const int channel = std::max (0, (int) value (pChannel) - 1);
    keyQueue[(size_t) start1] = { 0, (std::uint8_t) ((velocity > 0.0f ? 0x90 : 0x80) | channel), (std::uint8_t) (note & 127),
                                  (std::uint8_t) juce::jlimit (0, 127, juce::roundToInt (velocity * 127.0f)) };
    keyFifo.finishedWrite (1);
}

void SynthProcessor::readParameters() noexcept
{
    float* p = engine->params();
    for (int i = 0; i < kNumParams; ++i)
        p[i] = values[(size_t) i]->load (std::memory_order_relaxed);
}

void SynthProcessor::prepareDsp (double sampleRate, int)
{
    engine->prepare (sampleRate);
    readParameters();
    numEvents = 0;
}

void SynthProcessor::onHostReset() noexcept
{
    engine->reset();
    numEvents = 0;
}

void SynthProcessor::processMidi (const juce::MidiBuffer& midi) noexcept
{
    // events left over mean the last block was bypassed: apply them now, so that no note hangs
    for (int i = 0; i < numEvents; ++i)
        engine->handle (events[(size_t) i]);
    numEvents = 0;
    for (const auto meta : midi)
    {
        if (meta.numBytes < 2 || meta.numBytes > 3 || meta.data[0] >= 0xf0)
            continue;
        const MidiEvent e { juce::jmax (0, meta.samplePosition), meta.data[0], meta.data[1],
                            meta.numBytes > 2 ? meta.data[2] : (std::uint8_t) 0 };
        if (numEvents < kMaxEvents)
            events[(size_t) numEvents++] = e;
        else
            engine->handle (e); // too many for one block: at its start
    }
}

void SynthProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2 || n <= 0)
        return;
    float* l = buffer.getWritePointer (0);
    float* r = buffer.getWritePointer (1);
    for (int i = 0; i < n; ++i)
    {
        l[i] = std::isfinite (l[i]) ? juce::jlimit (-16.0f, 16.0f, l[i]) : 0.0f;
        r[i] = std::isfinite (r[i]) ? juce::jlimit (-16.0f, 16.0f, r[i]) : 0.0f;
    }
    if (isMonoOn())
        for (int i = 0; i < n; ++i)
            l[i] = r[i] = 0.5f * (l[i] + r[i]);

    readParameters();
    int start1, size1, start2, size2;
    keyFifo.prepareToRead (keyFifo.getNumReady(), start1, size1, start2, size2);
    for (int i = 0; i < size1; ++i)
        engine->handle (keyQueue[(size_t) (start1 + i)]);
    for (int i = 0; i < size2; ++i)
        engine->handle (keyQueue[(size_t) (start2 + i)]);
    keyFifo.finishedRead (size1 + size2);

    engine->render (l, r, n, events.data(), numEvents, dsp::readHostTempo (getPlayHead()));
    numEvents = 0;

    if (isMonoOn())
        for (int i = 0; i < n; ++i)
            l[i] = r[i] = 0.5f * (l[i] + r[i]);
    for (int c = 0; c < 2; ++c)
        meters.holdMax (c, juce::Decibels::gainToDecibels (buffer.getMagnitude (c, 0, n), -100.0f));
}

juce::AudioProcessorEditor* SynthProcessor::createEditor() { return new SynthEditor (*this); }
} // namespace ofx::synth
