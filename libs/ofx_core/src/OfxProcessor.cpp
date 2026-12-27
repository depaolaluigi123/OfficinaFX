#include <ofx/core/OfxProcessor.h>
#include <ofx/core/Translations.h>

namespace ofx::core
{
OfxProcessor::APVTS::ParameterLayout OfxProcessor::finishLayout (APVTS::ParameterLayout layout)
{
    layout.add (makeBool (suite_ids::mono, "Mono", false));
    layout.add (makeBool (suite_ids::bypass, "Bypass", false));
    return layout;
}

OfxProcessor::OfxProcessor (const BusesProperties& buses, const juce::String& name, APVTS::ParameterLayout layout)
    : juce::AudioProcessor (buses),
      apvts (*this, nullptr, "OfxState", finishLayout (std::move (layout))),
      pluginName (name)
{
    Translations::get().initialise (name);
    monoValue = apvts.getRawParameterValue (suite_ids::mono);
    bypassValue = apvts.getRawParameterValue (suite_ids::bypass);
    bypassParam = apvts.getParameter (suite_ids::bypass);
}

bool OfxProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto stereo = juce::AudioChannelSet::stereo();

    if (layouts.getMainInputChannelSet() != stereo || layouts.getMainOutputChannelSet() != stereo)
        return false;

    if (layouts.inputBuses.size() > 1)
    {
        const auto& sc = layouts.getChannelSet (true, 1);
        if (! sc.isDisabled() && sc != stereo)
            return false;
    }

    return true;
}

bool OfxProcessor::isSidechainActive() const
{
    if (getBusCount (true) < 2)
        return false;
    const auto* bus = getBus (true, 1);
    return bus != nullptr && bus->isEnabled() && bus->getNumberOfChannels() == 2;
}

bool OfxProcessor::isSidechainConnected() const
{
    return isSidechainActive() && (wrapperType != wrapperType_LV2 || sidechainSignalSeen);
}

int OfxProcessor::getNumPrograms()
{
    return programsArePresets() ? juce::jmax (1, getPresets().getNumFactory()) : 1;
}

int OfxProcessor::getCurrentProgram()
{
    if (! programsArePresets())
        return 0;
    const int index = getPresets().getCurrentIndex();
    return index >= 0 && index < getPresets().getNumFactory() ? index : 0;
}

void OfxProcessor::setCurrentProgram (int index)
{
    if (programsArePresets() && index >= 0 && index < getPresets().getNumFactory())
        getPresets().loadPreset (index);
}

const juce::String OfxProcessor::getProgramName (int index)
{
    if (programsArePresets() && index >= 0 && index < getPresets().getNumFactory())
        return getPresets().getAllNames()[index];
    return {};
}

void OfxProcessor::reserveBypassLatency (int maxLatencySamples)
{
    reservedLatency = juce::jmax (reservedLatency, maxLatencySamples);
}

void OfxProcessor::prepareToPlay (double sampleRate, int maxBlockSize)
{
    maxBlock = juce::jmax (1, maxBlockSize);
    reservedLatency = 0;
    sidechainSignalSeen = false;
    prepareDsp (sampleRate, maxBlock);

    const int needed = juce::jmax (reservedLatency, (int) std::ceil (sampleRate)) + maxBlock + 1;
    const int size = juce::nextPowerOfTwo (needed);
    for (auto& ring : dryRing)
        ring.assign ((size_t) size, 0.0f);
    dryMask = size - 1;
    dryWrite = 0;
    dryScratch.setSize (2, maxBlock);
    dryScratch.clear();
    fadeStep = (float) (1.0 / juce::jmax (1.0, 0.005 * sampleRate));
    bypassMix = bypassValue->load() > 0.5f ? 1.0f : 0.0f;
}

void OfxProcessor::reset()
{
    for (auto& ring : dryRing)
        std::fill (ring.begin(), ring.end(), 0.0f);
    dryWrite = 0;
    onHostReset();
}

void OfxProcessor::pushDry (const juce::AudioBuffer<float>& buffer, int numSamples) noexcept
{
    const int chans = juce::jmin (2, buffer.getNumChannels());
    for (int ch = 0; ch < chans; ++ch)
    {
        const float* in = buffer.getReadPointer (ch);
        float* ring = dryRing[ch].data();
        for (int i = 0; i < numSamples; ++i)
            ring[(dryWrite + i) & dryMask] = in[i];
    }
}

void OfxProcessor::readDry (float* dest, int channel, int numSamples, int delay) const noexcept
{
    const float* ring = dryRing[channel].data();
    for (int i = 0; i < numSamples; ++i)
        dest[i] = ring[(dryWrite + i - delay) & dryMask];
}

void OfxProcessor::processInternal (juce::AudioBuffer<float>& buffer, bool bypassed)
{
    juce::ScopedNoDenormals noDenormals;

    const int n = buffer.getNumSamples();
    if (n == 0)
        return;

    // LV2: the sidechain counts as connected once it has carried any signal (see isSidechainConnected).
    if (wrapperType == wrapperType_LV2 && ! sidechainSignalSeen && buffer.getNumChannels() >= 4)
        for (int ch = 2; ch < 4 && ! sidechainSignalSeen; ++ch)
            sidechainSignalSeen = buffer.getMagnitude (ch, 0, n) > 0.0f;

    if (dryRing[0].empty()) // prepareToPlay() not called: behave as a plain switch
    {
        if (! bypassed)
            processDsp (buffer);
        return;
    }

    const int chans = juce::jmin (2, buffer.getNumChannels());
    const float target = bypassed ? 1.0f : 0.0f;
    const int capacity = dryMask + 1;
    const int delay = juce::jlimit (0, juce::jmax (0, capacity - n - 1), getLatencySamples());

    pushDry (buffer, n);

    if (bypassMix == 0.0f && target == 0.0f)
    {
        processDsp (buffer);
    }
    else if (bypassMix == 1.0f && target == 1.0f)
    {
        for (int ch = 0; ch < chans; ++ch)
            readDry (buffer.getWritePointer (ch), ch, n, delay);
    }
    else if (n <= dryScratch.getNumSamples() && chans == 2)
    {
        // transition: cross-fade between the processed signal and the delayed dry signal
        for (int ch = 0; ch < 2; ++ch)
            readDry (dryScratch.getWritePointer (ch), ch, n, delay);

        processDsp (buffer);

        float mix = bypassMix;
        float* l = buffer.getWritePointer (0);
        float* r = buffer.getWritePointer (1);
        const float* dl = dryScratch.getReadPointer (0);
        const float* dr = dryScratch.getReadPointer (1);
        for (int i = 0; i < n; ++i)
        {
            if (mix < target)
                mix = juce::jmin (target, mix + fadeStep);
            else if (mix > target)
                mix = juce::jmax (target, mix - fadeStep);
            l[i] += mix * (dl[i] - l[i]);
            r[i] += mix * (dr[i] - r[i]);
        }
        bypassMix = mix;
    }
    else // oversized block: switch immediately
    {
        bypassMix = target;
        if (bypassed)
            for (int ch = 0; ch < chans; ++ch)
                readDry (buffer.getWritePointer (ch), ch, n, delay);
        else
            processDsp (buffer);
    }

    dryWrite = (dryWrite + n) & dryMask;
}

void OfxProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    const bool bypassed = bypassValue->load() > 0.5f;
    processMidi (midi);
    processInternal (buffer, bypassed);
    finishMidi (midi, buffer.getNumSamples(), bypassed);
}

void OfxProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    processMidi (midi);
    processInternal (buffer, true);
    finishMidi (midi, buffer.getNumSamples(), true);
}

void OfxProcessor::finishMidi (juce::MidiBuffer& midi, int numSamples, bool bypassed) noexcept
{
    if (! producesMidi())
        return;
    midi.clear();
    writeMidi (midi, numSamples, bypassed);
}

void OfxProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    if (auto xml = state.createXml())
    {
        xml->setAttribute ("ofxVersion", kStateVersion);
        copyXmlToBinary (*xml, destData);
    }
}

void OfxProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}
} // namespace ofx::core
