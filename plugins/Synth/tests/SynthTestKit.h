// OfficinaFX Synth - helpers of the tests: a player with timed MIDI and a host clock.
#pragma once

#include <ofx/test/ProcessorTests.h>

#include <SynthEditor.h>
#include <SynthProcessor.h>

#include <complex>
#include <map>

namespace synthtest
{
using Plugin = ofx::synth::SynthProcessor;
using namespace ofx::synth;
using ofxtest::Signal;

struct Clock : juce::AudioPlayHead
{
    double bpm = 120.0, ppq = 0.0;
    bool playing = true;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        p.setBpm (bpm);
        p.setPpqPosition (ppq);
        p.setIsPlaying (playing);
        return p;
    }
};

struct Stereo
{
    Signal l, r;
};

/** A prepared synth; events are given in absolute samples from its start. */
struct Player
{
    explicit Player (double rate = ofxtest::sampleRate()) : fs (rate), rig (false, 4096, rate) {}
    ~Player() { rig.proc.setPlayHead (nullptr); }

    void set (int index, float value) { rig.set (paramId (index).toRawUTF8(), value); }
    float get (int index) { return rig.proc.value (index); }

    void at (double seconds, const juce::MidiMessage& m) { events.insert ({ (long long) std::llround (seconds * fs), m }); }
    void on (double seconds, int note, int velocity = 100, int channel = 1)
    {
        at (seconds, juce::MidiMessage::noteOn (channel, note, (juce::uint8) velocity));
    }
    void off (double seconds, int note, int channel = 1) { at (seconds, juce::MidiMessage::noteOff (channel, note)); }
    void cc (double seconds, int number, int value, int channel = 1)
    {
        at (seconds, juce::MidiMessage::controllerEvent (channel, number, value));
    }
    void withClock (double bpm)
    {
        clock = std::make_unique<Clock>();
        clock->bpm = bpm;
        rig.proc.setPlayHead (clock.get());
    }

    Stereo run (double seconds, std::vector<int> blocks = { 480 }, const Signal* input = nullptr)
    {
        const int total = (int) std::llround (seconds * fs);
        Stereo out { Signal ((size_t) total), Signal ((size_t) total) };
        juce::AudioBuffer<float> buffer (2, 4096);
        juce::MidiBuffer midi;
        int done = 0;
        size_t k = 0;
        while (done < total)
        {
            const int n = std::min (blocks[k++ % blocks.size()], total - done);
            juce::AudioBuffer<float> view (buffer.getArrayOfWritePointers(), 2, n);
            view.clear();
            if (input != nullptr)
                for (int i = 0; i < n && done + i < (int) input->size(); ++i)
                {
                    view.setSample (0, i, (*input)[(size_t) (done + i)]);
                    view.setSample (1, i, (*input)[(size_t) (done + i)]);
                }
            midi.clear();
            for (auto it = events.lower_bound (position); it != events.end() && it->first < position + n; ++it)
                midi.addEvent (it->second, (int) (it->first - position));
            if (clock != nullptr)
                clock->ppq = (double) position * clock->bpm / (60.0 * fs);
            rig.proc.processBlock (view, midi);
            std::copy (view.getReadPointer (0), view.getReadPointer (0) + n, out.l.begin() + done);
            std::copy (view.getReadPointer (1), view.getReadPointer (1) + n, out.r.begin() + done);
            done += n;
            position += n;
        }
        return out;
    }

    /** A plain sound: one oscillator, no filter, no velocity, short envelope, no limiter. */
    void plain (int wave = wSine)
    {
        set (osc (0, oWave), (float) wave);
        set (filter (0, fOn), 0);
        set (pVelAmount, 0);
        set (pLimiterOn, 0);
        set (env (0, eSustain), 1);
        set (env (0, eRelease), 20);
    }
    void route (int slot, int source, int dest, float amount)
    {
        set (matrix (slot, mSource), (float) source);
        set (matrix (slot, mDest), (float) dest);
        set (matrix (slot, mAmount), amount);
    }

    double fs;
    ofxtest::Rig<Plugin> rig;
    std::multimap<long long, juce::MidiMessage> events;
    std::unique_ptr<Clock> clock;
    long long position = 0;
};

/** Frequency of the partial near `expected`: the drift of its phase between two windows. */
inline double partialHz (const Signal& s, size_t from, size_t window, double expected, double fs)
{
    const size_t hop = window / 8;
    const auto bin = [&] (size_t start)
    {
        std::complex<double> sum = 0.0;
        for (size_t i = 0; i < window; ++i)
        {
            const double w = 0.5 - 0.5 * std::cos (2.0 * ofxtest::kTestPi * (double) i / (double) window);
            sum += w * (double) s[start + i] * std::polar (1.0, -2.0 * ofxtest::kTestPi * expected * (double) (start + i) / fs);
        }
        return sum;
    };
    double total = 0.0;
    int count = 0;
    for (size_t a = from; a + window + hop <= s.size() && count < 6; a += window / 2, ++count)
        total += std::arg (bin (a + hop) * std::conj (bin (a)));
    return expected + total / std::max (1, count) * fs / (2.0 * ofxtest::kTestPi * (double) hop);
}

/** Power spectrum (Blackman-Harris window) of 2^order samples from `from`. */
inline std::vector<double> spectrum (const Signal& s, size_t from, int order)
{
    const size_t n = (size_t) 1 << order;
    std::vector<std::complex<double>> a (n);
    for (size_t i = 0; i < n; ++i)
    {
        const double x = 2.0 * ofxtest::kTestPi * (double) i / (double) n;
        const double w = 0.35875 - 0.48829 * std::cos (x) + 0.14128 * std::cos (2 * x) - 0.01168 * std::cos (3 * x);
        a[i] = w * (from + i < s.size() ? (double) s[from + i] : 0.0);
    }
    for (size_t i = 1, j = 0; i < n; ++i)
    {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j)
            std::swap (a[i], a[j]);
    }
    for (size_t len = 2; len <= n; len <<= 1)
    {
        const auto step = std::polar (1.0, -2.0 * ofxtest::kTestPi / (double) len);
        for (size_t i = 0; i < n; i += len)
        {
            std::complex<double> w = 1.0;
            for (size_t j = 0; j < len / 2; ++j)
            {
                const auto u = a[i + j], v = a[i + j + len / 2] * w;
                a[i + j] = u + v;
                a[i + j + len / 2] = u - v;
                w *= step;
            }
        }
    }
    std::vector<double> power (n / 2);
    for (size_t i = 0; i < n / 2; ++i)
        power[i] = std::norm (a[i]);
    return power;
}

/** Energy in dB between two frequencies. */
inline double bandDb (const std::vector<double>& power, double fs, double lo, double hi)
{
    const double step = fs / (2.0 * (double) power.size());
    double sum = 1.0e-30;
    for (size_t i = 0; i < power.size(); ++i)
        if (i * step >= lo && i * step < hi)
            sum += power[i];
    return 10.0 * std::log10 (sum);
}
} // namespace synthtest
