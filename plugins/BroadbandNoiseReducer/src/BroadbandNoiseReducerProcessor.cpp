#include "BroadbandNoiseReducerProcessor.h"

#include "BroadbandNoiseReducerEditor.h"
#include "BroadbandNoiseReducerIds.h"
#include "BroadbandNoiseReducerPresets.h"
#include "BroadbandNoiseReducerStrings.h"

namespace ofx::broadbandnoisereducer
{
using namespace core;

juce::AudioProcessor::BusesProperties BroadbandNoiseReducerProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

namespace
{
// Compact text for the small band knobs: "1500 Hz", "12.0k" from 10 kHz up (parsed back with or without the unit)
juce::String bandFreqText (float hz, int) { return hz >= 10000.0f ? juce::String (hz / 1000.0f, 1) + "k" : juce::String (hz, 0) + " Hz"; }
float bandFreqParse (const juce::String& t)
{
    const auto l = t.trim().toLowerCase();
    return l.contains ("k") ? l.getFloatValue() * 1000.0f : l.getFloatValue();
}
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout BroadbandNoiseReducerProcessor::createLayout()
{
    APVTS::ParameterLayout l;
    l.add (makeChoice (ids::mode, "Mode", { "Simple", "Manual", "Adaptive", "Dialogue" }, kSimple));
    l.add (makeFloat (ids::amount, "Amount", linearRange (0.0f, 100.0f, 1.0f), 50.0f, "%", 0));
    l.add (makeFloat (ids::threshold, "Threshold", linearRange (-50.0f, 50.0f, 0.1f), 0.0f, "dB", 1));
    l.add (makeFloat (ids::reduction, "Reduction", linearRange (0.0f, 60.0f, 0.5f), 24.0f, "dB", 1));
    l.add (makeFloat (ids::attack, "Attack", logRange (1.0f, 200.0f), 8.0f, "ms", 0));
    l.add (makeFloat (ids::release, "Release", logRange (10.0f, 1000.0f), 120.0f, "ms", 0));
    l.add (makeFloat (ids::smoothing, "Smoothing", linearRange (0.0f, 100.0f, 1.0f), 50.0f, "%", 0));
    l.add (makeFloat (ids::transients, "Transients", linearRange (0.0f, 100.0f, 1.0f), 25.0f, "%", 0));
    l.add (makeBool (ids::learn, "Learn", false));
    l.add (makeBool (ids::adaptive, "Adaptive profile", false));
    l.add (makeChoice (ids::resolution, "Resolution", { "512", "1024", "2048", "4096", "8192" }, 2));
    l.add (makeFloat (ids::hfShelfFreq, "HF shelf frequency", logRange (1000.0f, 16000.0f), 6000.0f, "Hz", 0));
    l.add (makeFloat (ids::hfShelfGain, "HF shelf gain", linearRange (0.0f, 24.0f, 0.5f), 0.0f, "dB", 1));
    static constexpr float defFreq[5] = { 100.0f, 400.0f, 1500.0f, 5000.0f, 12000.0f };
    for (int k = 0; k < 5; ++k)
    {
        l.add (makeFloat (ids::bandFreq[k], ("Band frequency " + juce::String (k + 1)).toRawUTF8(),
                          logRange (20.0f, 20000.0f), defFreq[k], "Hz", 0, bandFreqText, bandFreqParse));
        l.add (makeFloat (ids::bandThreshold[k], ("Band threshold " + juce::String (k + 1)).toRawUTF8(),
                          linearRange (-12.0f, 12.0f, 0.1f), 0.0f, "dB", 1));
        l.add (makeFloat (ids::bandReduction[k], ("Band reduction " + juce::String (k + 1)).toRawUTF8(),
                          linearRange (-12.0f, 12.0f, 0.1f), 0.0f, "dB", 1));
    }
    l.add (makeFloat (ids::bandQ, "Band Q", logRange (0.3f, 4.0f), 1.0f, "", 2));
    l.add (makeBool (ids::deHiss, "De-hiss", false));
    l.add (makeFloat (ids::hissReduction, "Hiss reduction", linearRange (0.0f, 24.0f, 0.5f), 6.0f, "dB", 1));
    l.add (makeFloat (ids::hissCutoff, "Hiss cutoff", logRange (2000.0f, 16000.0f), 8000.0f, "Hz", 0));
    l.add (makeFloat (ids::warmth, "Warmth", linearRange (0.0f, 100.0f, 1.0f), 0.0f, "%", 0));
    l.add (makeBool (ids::midSide, "Mid/Side", false));
    l.add (makeChoice (ids::listen, "Listen", { "Output", "Noise only" }, 0));
    for (int k = 0; k < 6; ++k)
        l.add (makeFloat (ids::dband[k], ("Dialogue band " + juce::String (k + 1)).toRawUTF8(),
                          linearRange (-12.0f, 12.0f, 0.1f), 0.0f, "dB", 1));
    l.add (makeBool (ids::suggest, "Suggest", false));
    return l;
}

BroadbandNoiseReducerProcessor::BroadbandNoiseReducerProcessor()
    : OfxProcessor (makeBuses(), "BroadbandNoiseReducer", createLayout()),
      presets (apvts, "BroadbandNoiseReducer", makeFactoryPresets())
{
    registerStrings();
    for (auto& s : suggested)
        s.store (0.0f);
    shape.prepare();
    apvts.addParameterListener (ids::resolution, this);
    startTimerHz (20);
}

BroadbandNoiseReducerProcessor::~BroadbandNoiseReducerProcessor()
{
    stopTimer();
    apvts.removeParameterListener (ids::resolution, this);
}

juce::AudioProcessorEditor* BroadbandNoiseReducerProcessor::createEditor()
{
    return new BroadbandNoiseReducerEditor (*this);
}

void BroadbandNoiseReducerProcessor::parameterChanged (const juce::String&, float value)
{
    // The reported latency follows the selected frame size. Host automation may call this on the audio
    // thread, where setLatencySamples must not run: publish the value and let the timer apply it.
    const int lat = frameSize (juce::jlimit (0, kNumSizes - 1, (int) std::lround (value)));
    if (juce::MessageManager::getInstanceWithoutCreating() != nullptr
        && juce::MessageManager::getInstanceWithoutCreating()->isThisTheMessageThread())
    {
        pendingLatency.store (-1);
        setLatencySamples (lat);
    }
    else
        pendingLatency.store (lat);
}

void BroadbandNoiseReducerProcessor::timerCallback()
{
    const int lat = pendingLatency.exchange (-1);
    if (lat >= 0)
        setLatencySamples (lat);
}

void BroadbandNoiseReducerProcessor::rebuildCells()
{
    for (int i = 0; i < kNumSizes; ++i)
    {
        const int N = frameSize (i);
        cells[i].assign ((size_t) N / 2 + 1, 0);
        for (int k = 0; k <= N / 2; ++k)
            cells[i][(size_t) k] = cellOfFrequency (k * fs / N, fs * 0.5);
        grids[i].prepare (i, fs);
    }
}

void BroadbandNoiseReducerProcessor::prepareDsp (double sampleRate, int)
{
    fs = sampleRate;
    for (auto& c : channels)
        c.prepare();
    channels[0].setPublisher (true);
    rebuildCells();
    shape.sizeIdx = -1;
    curSize = juce::jlimit (0, kNumSizes - 1, (int) val (ids::resolution));
    learning = false;
    learningFlag.store (false);
    prevLearn = val (ids::learn);
    prevSuggest = val (ids::suggest);
    setLatencySamples (frameSize (curSize));
}

Settings BroadbandNoiseReducerProcessor::readSettings() const
{
    Settings s;
    s.mode = val (ids::mode);
    s.adaptive = val (ids::adaptive);
    s.deHiss = val (ids::deHiss);
    s.noiseOnly = val (ids::listen) > 0.5f ? 1.0 : 0.0;
    s.amount = val (ids::amount);
    s.thr = val (ids::threshold);
    s.red = val (ids::reduction);
    s.attackMs = val (ids::attack);
    s.releaseMs = val (ids::release);
    s.smoothing = val (ids::smoothing);
    s.transients = val (ids::transients);
    s.hfFreq = val (ids::hfShelfFreq);
    s.hfGain = val (ids::hfShelfGain);
    s.bandQ = val (ids::bandQ);
    s.hissRed = val (ids::hissReduction);
    s.hissCut = val (ids::hissCutoff);
    s.warmth = val (ids::warmth);
    for (int k = 0; k < 5; ++k)
    {
        s.bandFreq[k] = val (ids::bandFreq[k]);
        s.bandThr[k] = val (ids::bandThreshold[k]);
        s.bandRed[k] = val (ids::bandReduction[k]);
    }
    for (int k = 0; k < 6; ++k)
        s.dband[k] = val (ids::dband[k]);
    return s;
}

void BroadbandNoiseReducerProcessor::finishLearning (int sizeIdx)
{
    Profile p;
    int have = 0;
    double v[kCells];
    for (int j = 0; j < kCells; ++j)
    {
        double sum = 0.0, cnt = 0.0;
        for (int c = 0; c < 2; ++c)
        {
            sum += channels[c].getCellSum()[(size_t) j];
            cnt += channels[c].getCellCnt()[(size_t) j];
        }
        v[j] = cnt > 0.0 ? sum / cnt : -1.0;
        have += cnt > 0.0 ? 1 : 0;
    }
    if (have > 0)
    {
        // cells without bins at this resolution take the nearest measured neighbour
        double last = -1.0;
        for (int j = 0; j < kCells; ++j) { if (v[j] >= 0.0) last = v[j]; else if (last >= 0.0) v[j] = last; }
        last = -1.0;
        for (int j = kCells - 1; j >= 0; --j) { if (v[j] >= 0.0) last = v[j]; else v[j] = last; }
        for (int j = 0; j < kCells; ++j)
            p.psd[j] = (float) v[j];
        p.valid = true;
        profile = p;
        profileValid.store (true);
    }
    (void) sizeIdx;
    learning = false;
    learningFlag.store (false);
    learnDone.store (true);
}

void BroadbandNoiseReducerProcessor::onHostReset() noexcept
{
    // The profile, a capture in progress and the analyzer publication are kept.
    for (auto& c : channels)
        c.resetAudio (curSize);
}

void BroadbandNoiseReducerProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    const int nch = juce::jmin (2, buffer.getNumChannels());
    const bool mono = isMonoOn() && nch == 2;
    const bool ms = val (ids::midSide) > 0.5f && nch == 2 && ! mono;
    const int chans = mono ? 1 : nch;

    if (stagedPending.exchange (false))
    {
        profile = staged;
        profileValid.store (profile.valid);
    }
    const int size = juce::jlimit (0, kNumSizes - 1, (int) val (ids::resolution));
    if (size != curSize)
    {
        curSize = size;
        for (auto& c : channels)
            c.resetState (size);
        learning = false;
        learningFlag.store (false);
    }
    const Settings s = readSettings();
    shape.update (s, size, fs);

    const float lr = val (ids::learn);
    if (lr > 0.5f && prevLearn <= 0.5f)
    {
        learning = true;
        learningFlag.store (true);
        const double hopSec = (frameSize (size) / 4) / fs;
        learnTarget = juce::jmax (8, (int) std::ceil (1.5 / hopSec));
        for (auto& c : channels)
            c.startLearning (size);
    }
    prevLearn = lr;

    FrameContext ctx;
    ctx.sizeIdx = size;
    ctx.fs = fs;
    ctx.settings = &s;
    ctx.shape = &shape;
    ctx.profile = &profile;
    ctx.cellOf = cells[size].data();
    ctx.analyzer = &analyzer;
    ctx.grid = &grids[size];
    ctx.learning = learning;
    const bool wantTracker = s.mode > 1.5 && s.mode < 2.5 ? true : (s.adaptive > 0.5 || (s.mode < 0.5 && ! profile.valid));
    ctx.useTracker = wantTracker;
    ctx.haveSource = wantTracker || profile.valid;

    const float sg = val (ids::suggest);
    if (sg > 0.5f && prevSuggest <= 0.5f)
    {
        double db[6] = {};
        if (ctx.haveSource)
            channels[0].bandNoiseDb (ctx, db);
        double mean = 0.0;
        for (double d : db) mean += d / 6.0;
        for (int i = 0; i < 6; ++i)
            suggested[i].store ((float) juce::jlimit (-12.0, 12.0, 0.5 * (db[i] - mean)));
        suggestReady.store (true);
    }
    prevSuggest = sg;

    float peak[2] = { 0.0f, 0.0f };
    for (int i = 0; i < n; ++i)
    {
        float in[2] = { 0.0f, 0.0f };
        for (int c = 0; c < nch; ++c)
        {
            const float x = buffer.getReadPointer (c)[i];
            in[c] = std::isfinite (x) ? x : 0.0f;
        }
        float x0 = in[0], x1 = in[1];
        if (mono || ms)
        {
            x0 = 0.5f * (in[0] + in[1]);
            x1 = 0.5f * (in[0] - in[1]);
        }
        float y0 = channels[0].process (x0, ctx), y1 = 0.0f;
        if (chans == 2)
            y1 = channels[1].process (x1, ctx);
        float o0 = y0, o1 = y1;
        if (mono)
            o0 = o1 = y0;
        else if (ms)
        {
            o0 = y0 + y1;
            o1 = y0 - y1;
        }
        float o[2] = { o0, o1 };
        for (int c = 0; c < nch; ++c)
        {
            const float v = std::isfinite (o[c]) ? juce::jlimit (-16.0f, 16.0f, o[c]) : 0.0f;
            buffer.getWritePointer (c)[i] = v;
            peak[c] = juce::jmax (peak[c], std::abs (v));
        }
    }
    if (learning)
    {
        if (channels[0].getLearnFrames() >= learnTarget)
            finishLearning (size);
        else if (lr < 0.5f)
        {
            learning = false;
            learningFlag.store (false);
        }
    }
    meters.holdMax (kMeterOutL, (float) dsp::gainToDb (peak[0]));
    meters.holdMax (kMeterOutR, (float) dsp::gainToDb (peak[1]));
    meters.set (kMeterReduction, (float) channels[0].getReductionDb());
}

void BroadbandNoiseReducerProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    if (profileValid.load())
    {
        juce::String t;
        for (int j = 0; j < kCells; ++j)
            t << juce::String (profile.psd[j], 9) << (j + 1 < kCells ? "," : "");
        state.setProperty ("noiseProfile", t, nullptr);
    }
    if (auto xml = state.createXml())
    {
        xml->setAttribute ("ofxVersion", kStateVersion);
        copyXmlToBinary (*xml, dest);
    }
}

void BroadbandNoiseReducerProcessor::setStateInformation (const void* data, int size)
{
    OfxProcessor::setStateInformation (data, size);
    if (auto xml = getXmlFromBinary (data, size))
    {
        const auto t = xml->getStringAttribute ("noiseProfile");
        juce::StringArray parts;
        parts.addTokens (t, ",", "");
        if (parts.size() == kCells)
        {
            for (int j = 0; j < kCells; ++j)
                staged.psd[j] = parts[j].getFloatValue();
            staged.valid = true;
            stagedPending.store (true);
        }
    }
}
} // namespace ofx::broadbandnoisereducer
