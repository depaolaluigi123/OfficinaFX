#include "LoFiProcessor.h"

#include "LoFiEditor.h"
#include "LoFiIds.h"
#include "LoFiPresets.h"
#include "LoFiStrings.h"

#include <ofx/dsp/Math.h>

#include <algorithm>
#include <cmath>

namespace ofx::lofi
{
using namespace core;

juce::AudioProcessor::BusesProperties LoFiProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout LoFiProcessor::createLayout()
{
    APVTS::ParameterLayout l;
    auto hz = [] (float v, int) { return formatFrequency (v); };
    auto parse = [] (const juce::String& t) { return parseFrequency (t); };
    l.add (makeFloat (ids::bitDepth, "Bit Depth", linearRange (1.0f, 24.0f, 0.01f), 24.0f, "bit", 1));
    l.add (makeFloat (ids::sampleRate, "Sample Rate", logRange (200.0f, 192000.0f), 192000.0f, "Hz", 0, hz, parse));
    l.add (makeChoice (ids::aliasing, "Aliasing", { "Raw", "Filtered" }, kRaw));
    l.add (makeFloat (ids::jitter, "Jitter", linearRange (0.0f, 100.0f, 0.1f), 0.0f, "%", 0));
    l.add (makeFloat (ids::saturation, "Saturation", linearRange (0.0f, 100.0f, 0.1f), 0.0f, "%", 0));
    l.add (makeFloat (ids::lpPre, "Input Filter", logRange (20.0f, 20000.0f), 20000.0f, "Hz", 0, hz, parse));
    l.add (makeFloat (ids::lpPost, "Output Filter", logRange (20.0f, 20000.0f), 20000.0f, "Hz", 0, hz, parse));
    l.add (makeBool (ids::linkResampler, "Link Resampler", false));
    l.add (makeFloat (ids::power, "Effect Amount", linearRange (0.0f, 100.0f, 0.1f), 100.0f, "%", 0));
    l.add (makeFloat (ids::mix, "Mix", linearRange (0.0f, 100.0f, 0.1f), 100.0f, "%", 0));
    l.add (makeFloat (ids::inGain, "Input Gain", linearRange (-24.0f, 24.0f, 0.1f), 0.0f, "dB", 1));
    l.add (makeFloat (ids::outGain, "Output Gain", linearRange (-24.0f, 12.0f, 0.1f), 0.0f, "dB", 1));
    return l;
}

LoFiProcessor::LoFiProcessor()
    : OfxProcessor (makeBuses(), "LoFi", createLayout()),
      presets (apvts, "LoFi", makeFactoryPresets())
{
    registerStrings();
    auto g = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    bits = g (ids::bitDepth);  rate = g (ids::sampleRate); alias = g (ids::aliasing); jit = g (ids::jitter);
    sat = g (ids::saturation); lpPre = g (ids::lpPre);     lpPost = g (ids::lpPost);  link = g (ids::linkResampler);
    power = g (ids::power);    mix = g (ids::mix);         inG = g (ids::inGain);     outG = g (ids::outGain);
}

juce::AudioProcessorEditor* LoFiProcessor::createEditor() { return new LoFiEditor (*this); }

void LoFiProcessor::prepareDsp (double sampleRate, int)
{
    fs = sampleRate;
    ch = {};
    rng = 0x2545F491u;
}

void LoFiProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    using ofx::dsp::BiquadType;
    const int n = buffer.getNumSamples();
    if (n == 0 || buffer.getNumChannels() < 2)
        return;

    const double bitDepth = bits->load();
    const bool crush = bitDepth < 23.99;
    const double M = std::max (1.0, std::pow (2.0, bitDepth - 1.0) - 1.0); // odd number of levels, 2M+1 <= 2^bits
    const double rateHz = std::min ((double) rate->load(), fs);
    const bool decimate = rateHz < fs * 0.999;
    const double inc = rateHz / fs;
    const bool filtered = (int) alias->load() == kFiltered;
    const double jitterAmt = jit->load() / 100.0 * 0.8;
    const double satAmt = sat->load() / 100.0;
    const double g = 1.0 + 9.0 * satAmt, gNorm = 1.0 / std::tanh (g);
    const bool preOn = lpPre->load() < 19999.0f;
    double postHz = lpPost->load();
    bool postOn = postHz < 19999.0;
    if (link->load() > 0.5f && decimate)
    {
        postHz = postOn ? std::min (postHz, 0.45 * rateHz) : 0.45 * rateHz;
        postOn = true;
    }
    postHz = std::min (postHz, 0.45 * fs);
    const double wetAmt = std::clamp ((double) mix->load() * power->load() / 10000.0, 0.0, 1.0);
    const double gin = ofx::dsp::dbToGain (inG->load()), gout = ofx::dsp::dbToGain (outG->load());

    const auto preC = ofx::dsp::makeBiquadCoeffs (BiquadType::LowPass, fs, std::min ((double) lpPre->load(), 0.45 * fs), 0.7071);
    const auto aliasC = ofx::dsp::makeBiquadCoeffs (BiquadType::LowPass, fs, std::max (20.0, 0.45 * rateHz), 0.7071);
    const auto postC = ofx::dsp::makeBiquadCoeffs (BiquadType::LowPass, fs, std::max (20.0, postHz), 0.7071);
    for (auto& c : ch)
        for (int s = 0; s < 2; ++s)
        {
            c.pre[(size_t) s].setCoeffs (preC);
            c.alias[(size_t) s].setCoeffs (aliasC);
            c.post[(size_t) s].setCoeffs (postC);
        }

    const bool mono = isMonoOn();
    float peak[2] = { 0.0f, 0.0f };
    for (int i = 0; i < n; ++i)
    {
        // one random value per sample, shared by both channels (same clock error on L and R)
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        const double rnd = (double) (rng >> 8) * (2.0 / 16777216.0) - 1.0;
        float v[2];
        for (int c = 0; c < 2; ++c)
        {
            auto& st = ch[(size_t) c];
            double dry = buffer.getReadPointer (c)[i];
            if (! std::isfinite (dry))
                dry = 0.0;
            double x = dry * gin;
            if (satAmt > 0.0)
                x = std::tanh (g * x) * gNorm;
            if (preOn)
                x = st.pre[1].process (st.pre[0].process (x));
            if (decimate)
            {
                if (filtered)
                    x = st.alias[1].process (st.alias[0].process (x));
                st.acc += inc * (1.0 + jitterAmt * rnd);
                if (st.acc >= 1.0)
                {
                    st.acc -= 1.0;
                    st.acc = std::min (st.acc, 1.0);
                    st.held = x;
                }
                x = st.held;
            }
            if (crush)
                x = std::round (std::clamp (x, -1.0, 1.0) * M) / M;
            if (postOn)
                x = st.post[1].process (st.post[0].process (x));
            v[c] = (float) ((dry + wetAmt * (x - dry)) * gout);
            if (! std::isfinite (v[c]))
                v[c] = 0.0f;
            v[c] = std::clamp (v[c], -16.0f, 16.0f);
        }
        if (mono)
            v[0] = v[1] = 0.5f * (v[0] + v[1]);
        for (int c = 0; c < 2; ++c)
        {
            buffer.getWritePointer (c)[i] = v[c];
            peak[c] = std::max (peak[c], std::abs (v[c]));
        }
    }
    meters.holdMax (0, (float) dsp::gainToDb (peak[0]));
    meters.holdMax (1, (float) dsp::gainToDb (peak[1]));
}
} // namespace ofx::lofi
