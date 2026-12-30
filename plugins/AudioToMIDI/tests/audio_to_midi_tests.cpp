// Tests: Audio to MIDI (stream validity, alignment, bends, mute, export, chord names and the usual processor checks).
#include <ofx/test/ProcessorTests.h>

#include <AudioToMidiProcessor.h>
#include <ChordName.h>

#include "../../../libs/ofx_dsp/tests/PluckSynth.h"

#include <cmath>
#include <map>

using Plugin = ofx::a2m::AudioToMidiProcessor;
namespace ids = ofx::a2m::ids;
using namespace plucktest;

namespace
{
struct Message
{
    std::int64_t sample;
    juce::MidiMessage midi;
};

/** Plays a signal through a rig, collecting the MIDI. `between` may change parameters before each block. */
std::vector<Message> play (ofxtest::Rig<Plugin>& rig, const std::vector<float>& x, std::vector<int> blocks = { 480 },
                           std::function<void (std::int64_t)> between = {}, std::vector<float>* audio = nullptr)
{
    std::vector<Message> out;
    size_t pos = 0, k = 0;
    juce::AudioBuffer<float> buffer (2, 4096);
    juce::MidiBuffer midi;
    while (pos < x.size())
    {
        const int n = (int) std::min<size_t> ((size_t) blocks[k++ % blocks.size()], x.size() - pos);
        if (between)
            between ((std::int64_t) pos);
        buffer.setSize (2, n, false, false, true);
        for (int c = 0; c < 2; ++c)
            buffer.copyFrom (c, 0, x.data() + pos, n);
        midi.clear();
        rig.proc.processBlock (buffer, midi);
        for (const auto m : midi)
        {
            // before the block only with the early MIDI timing
            OFX_CHECK (m.samplePosition < n && m.samplePosition >= -(int) (0.5 * ofxtest::sampleRate()));
            out.push_back ({ (std::int64_t) pos + m.samplePosition, m.getMessage() });
        }
        if (audio != nullptr)
            audio->insert (audio->end(), buffer.getReadPointer (0), buffer.getReadPointer (0) + n);
        pos += (size_t) n;
    }
    return out;
}

struct Validity
{
    bool valid = true;
    std::map<int, int> open; // channel * 128 + note
    void feed (const std::vector<Message>& list)
    {
        std::int64_t last = 0;
        for (const auto& m : list)
        {
            valid = valid && m.sample >= last;
            last = m.sample;
            const int key = m.midi.getChannel() * 128 + m.midi.getNoteNumber();
            if (m.midi.isNoteOn())
                valid = valid && open[key]++ == 0;
            else if (m.midi.isNoteOff())
                valid = valid && open[key]-- == 1;
        }
    }
    int hanging() const
    {
        int n = 0;
        for (const auto& [k, v] : open)
            n += v;
        return n;
    }
};

std::vector<float> phrase (double fs)
{
    std::mt19937 rng (2);
    std::vector<Pluck> p;
    strum (p, 0.2, { 45, 52, 57, 61, 64 }, 0.012, 0.8, rng);
    p.push_back ({ 1.2, 64, 0.3, 0.9, 0.2 });
    p.push_back ({ 1.55, 67, 0.3, 0.9, 0.2 });
    p.push_back ({ 1.9, 69, 0.4, 0.9, 0.2 });
    return render (fs, 2.6, p, -8.0);
}
} // namespace

OFX_TEST (fuzz) { ofxtest::checkFuzz<Plugin> ({ 500, 64.0f, 7, false }); }
OFX_TEST (state) { ofxtest::checkStateRoundTrip<Plugin>(); }
OFX_TEST (mono_switch) { ofxtest::checkMonoSwitch<Plugin>(); }
OFX_TEST (bypass) { ofxtest::checkBypass<Plugin>(); }
OFX_TEST (translations) { ofxtest::checkTranslations<Plugin>(); }
OFX_TEST (parameter_text) { ofxtest::checkParameterText<Plugin>(); }
OFX_TEST (presets) { ofxtest::checkPresetsProcess<Plugin>(); }
OFX_TEST (editor) { ofxtest::checkEditorRenders<Plugin>(); }
OFX_TEST (latency_impulse) { ofxtest::checkLatencyMatchesImpulse<Plugin>(); }

OFX_TEST (reported_latency)
{
    for (float instrument : { 0.0f, 1.0f })
        for (float response : { 0.0f, 1.0f })
        {
            ofxtest::Rig<Plugin> rig;
            rig.set (ids::instrument, instrument);
            rig.set (ids::response, response);
            rig.proc.prepareToPlay (ofxtest::sampleRate(), 4096);
            const double ms = 1000.0 * rig.proc.getLatencySamples() / ofxtest::sampleRate();
            std::printf ("    %s %s: %.1f ms\n", instrument > 0 ? "bass" : "guitar", response > 0 ? "studio" : "live", ms);
            OFX_CHECK (response > 0.0f ? ms > 350.0 && ms < 450.0 : ms == 0.0);
        }
}

// Early is Standard moved ahead by the reported latency, for hosts that send the MIDI of a plugin late by it.
OFX_TEST (early_midi_timing)
{
    const double fs = ofxtest::sampleRate();
    std::vector<Pluck> p;
    for (int i = 0; i < 6; ++i)
        p.push_back ({ 0.7 + 0.35 * i, 50 + 3 * i, 0.3, 0.9, 0.2 });
    const auto x = render (fs, 3.6, p, -8.0);
    std::array<std::vector<std::pair<std::int64_t, int>>, 2> sent;
    int latency = 0;
    for (int early : { 0, 1 })
    {
        ofxtest::Rig<Plugin> rig;
        rig.set (ids::midiTiming, early > 0 ? 2.0f : 1.0f);
        rig.proc.prepareToPlay (fs, 4096);
        latency = rig.proc.getLatencySamples();
        Validity v;
        const auto list = play (rig, x, { 64, 1, 700, 2048, 33 });
        v.feed (list);
        OFX_CHECK (v.valid);
        for (const auto& m : list)
            if (m.midi.isNoteOnOrOff())
                sent[(size_t) early].push_back ({ m.sample, (m.midi.isNoteOn() ? 1000 : 0) + m.midi.getNoteNumber() });
    }
    OFX_CHECK (sent[0].size() >= 12 && sent[0].size() == sent[1].size());
    for (size_t i = 0; i < std::min (sent[0].size(), sent[1].size()); ++i)
        OFX_CHECK (sent[1][i].first == sent[0][i].first - latency && sent[1][i].second == sent[0][i].second);
}

OFX_TEST (stream_valid_and_nothing_hangs)
{
    const double fs = ofxtest::sampleRate();
    std::mt19937 rng (17);
    std::uniform_real_distribution<float> uni (0.0f, 1.0f);
    ofxtest::Rig<Plugin> rig;
    Validity v;
    std::int64_t offset = 0;
    int ons = 0;
    // as many changes per second at every sample rate (the blocks are counted in samples)
    const float perSecond = (float) (44100.0 / fs);
    for (int round = 0; round < 40; ++round)
    {
        std::vector<Pluck> p;
        for (int i = 0; i < 10; ++i)
            p.push_back ({ 0.1 * i + 0.05 * uni (rng), 36 + (int) (uni (rng) * 48.0f), 0.05 + 0.5 * uni (rng), 0.2 + 0.8 * uni (rng), 0.2 });
        const auto x = render (fs, 1.2, p, -6.0 - 30.0 * uni (rng), (unsigned) round);
        auto list = play (rig, x, { 64, 1, 700, 2048, 33 },
                          [&] (std::int64_t)
                          {
                              if (uni (rng) < 0.02f * perSecond)
                              {
                                  auto& params = rig.proc.getParameters();
                                  auto* q = params[(int) (uni (rng) * (float) (params.size() - 1))];
                                  q->setValueNotifyingHost (uni (rng));
                              }
                              if (uni (rng) < 0.01f * perSecond)
                                  rig.set ("bypass", 0.0f);
                              if (uni (rng) < 0.003f * perSecond)
                                  rig.proc.reset();
                          });
        for (auto& m : list)
        {
            m.sample += offset;
            ons += m.midi.isNoteOn() ? 1 : 0;
        }
        offset += (std::int64_t) x.size();
        v.feed (list);
    }
    std::printf ("    %d note ons\n", ons);
    OFX_CHECK (ons > 50);
    OFX_CHECK (v.valid);
    // bypass ends everything
    rig.set ("bypass", 1.0f);
    auto last = play (rig, std::vector<float> (4096, 0.0f));
    for (auto& m : last)
        m.sample += offset;
    v.feed (last);
    OFX_CHECK (v.valid);
    OFX_CHECK (v.hanging() == 0);
}

OFX_TEST (events_sit_on_the_attacks)
{
    const double fs = ofxtest::sampleRate();
    for (float mode : { 0.0f, 1.0f })
        for (float response : { 0.0f, 1.0f })
        {
            std::vector<Pluck> p;
            for (int i = 0; i < 12; ++i)
                p.push_back ({ 0.2 + 0.35 * i, 48 + 3 * i, 0.3, 0.9, 0.2 });
            ofxtest::Rig<Plugin> rig;
            rig.set (ids::mode, mode);
            rig.set (ids::response, response);
            rig.proc.prepareToPlay (fs, 4096); // a host takes the new latency when told; here it is taken at once
            const auto list = play (rig, render (fs, 4.6, p, -8.0));
            const int latency = rig.proc.getLatencySamples();
            std::vector<double> errors;
            int found = 0, extra = 0;
            for (const auto& m : list)
            {
                if (! m.midi.isNoteOn())
                    continue;
                const double t = (double) (m.sample - latency) / fs; // Live: when it was sent
                bool matched = false;
                for (const auto& q : p)
                    if (q.note == m.midi.getNoteNumber() && std::abs (t - q.at) < 0.09)
                    {
                        errors.push_back (std::abs (t - q.at));
                        matched = true;
                    }
                found += matched ? 1 : 0;
                extra += matched ? 0 : 1;
                if (! matched)
                    std::printf ("    extra note %d at %.3f\n", m.midi.getNoteNumber(), t);
            }
            std::sort (errors.begin(), errors.end());
            const double median = errors.empty() ? 1.0 : errors[errors.size() / 2];
            std::printf ("    %s response %d: found %d/12 extra %d, alignment median %.1f ms, worst %.1f ms\n",
                         mode > 0 ? "poly" : "mono", (int) response, found, extra, 1000.0 * median,
                         errors.empty() ? -1.0 : 1000.0 * errors.back());
            OFX_CHECK (found >= 11);
            OFX_CHECK (extra <= 1);
            // Studio puts the notes on the attacks; Live sends them as soon as it knows them
            OFX_CHECK (median <= (response > 0.0f ? 0.008 : 0.09));
        }
}

OFX_TEST (mono_follows_a_bend)
{
    const double fs = ofxtest::sampleRate();
    // a harmonic tone: held on A3, bent a whole tone up between 0.6 s and 1.0 s, held
    std::vector<float> x ((size_t) (1.8 * fs), 0.0f);
    auto semitones = [] (double t) { return t < 0.6 ? 0.0 : t > 1.0 ? 2.0 : 2.0 * (t - 0.6) / 0.4; };
    double phase = 0.0;
    for (size_t i = (size_t) (0.2 * fs); i < x.size(); ++i)
    {
        const double t = i / fs;
        phase += kPi2 * 220.0 * std::pow (2.0, semitones (t) / 12.0) / fs;
        const double env = std::min (1.0, (t - 0.2) / 0.002) * std::exp (-(t - 0.2) / 3.0);
        x[i] = (float) (0.25 * env * (std::sin (phase) + 0.5 * std::sin (2 * phase) + 0.25 * std::sin (3 * phase)));
    }
    ofxtest::Rig<Plugin> rig;
    rig.set (ids::mode, 0.0f);
    rig.set (ids::bend, 1.0f);
    rig.set (ids::bendRange, 2.0f);
    const auto list = play (rig, x, { 64 });
    const int latency = rig.proc.getLatencySamples();
    int note = -1, bend = 8192, ons = 0;
    size_t next = 0;
    double worstHeld = 0.0, worstMoving = 0.0;
    for (double t = 0.35; t < 1.7; t += 0.01)
    {
        while (next < list.size() && (double) (list[next].sample - latency) / fs <= t)
        {
            const auto& m = list[next++].midi;
            if (m.isNoteOn())
            {
                note = m.getNoteNumber(), ++ons;
                std::printf ("    note %d at %.3f s\n", note, t);
            }
            else if (m.isPitchWheel())
                bend = m.getPitchWheelValue();
        }
        const double heard = note + 2.0 * (bend - 8192) / 8192.0;
        const double error = 100.0 * std::abs (heard - (57.0 + semitones (t)));
        if (t > 0.58 && t < 1.06)
            worstMoving = std::max (worstMoving, error);
        else
            worstHeld = std::max (worstHeld, error);
    }
    std::printf ("    notes %d, held error %.1f cents, during the bend %.1f cents\n", ons, worstHeld, worstMoving);
    OFX_CHECK (ons == 1);
    OFX_CHECK (worstHeld <= 10.0);
    OFX_CHECK (worstMoving <= 25.0);
}

OFX_TEST (mono_legato_without_bend)
{
    const double fs = ofxtest::sampleRate();
    // hammer-on: the pitch steps without a new attack
    std::vector<float> x ((size_t) (1.2 * fs), 0.0f);
    double phase = 0.0;
    for (size_t i = (size_t) (0.1 * fs); i < x.size(); ++i)
    {
        const double t = i / fs;
        phase += kPi2 * hz (t < 0.6 ? 57 : 60) / fs;
        x[i] = (float) (0.3 * std::min (1.0, (t - 0.1) / 0.002) * std::exp (-(t - 0.1) / 2.0)
                        * (std::sin (phase) + 0.5 * std::sin (2 * phase) + 0.2 * std::sin (3 * phase)));
    }
    ofxtest::Rig<Plugin> rig;
    rig.set (ids::mode, 0.0f);
    std::vector<int> notes;
    for (const auto& m : play (rig, x))
        if (m.midi.isNoteOn())
        {
            notes.push_back (m.midi.getNoteNumber());
            std::printf ("    note %d at %.3f s\n", notes.back(), (double) (m.sample - rig.proc.getLatencySamples()) / fs);
        }
    OFX_CHECK (notes == std::vector<int> ({ 57, 60 }));
}

OFX_TEST (mapping)
{
    const double fs = ofxtest::sampleRate();
    const auto x = phrase (fs);
    ofxtest::Rig<Plugin> rig;
    rig.set (ids::octave, 1.0f);
    rig.set (ids::semitone, -2.0f);
    rig.set (ids::channel, (float) ofx::a2m::kChannelPerVoice);
    rig.set (ids::velocityMode, 1.0f);
    rig.set (ids::fixedVelocity, 77.0f);
    const auto list = play (rig, x);
    Validity v;
    v.feed (list);
    OFX_CHECK (v.valid);
    std::set<int> channels;
    int shifted = 0, ons = 0;
    for (const auto& m : list)
        if (m.midi.isNoteOn())
        {
            ++ons;
            channels.insert (m.midi.getChannel());
            OFX_CHECK (m.midi.getVelocity() == 77);
            const int original = m.midi.getNoteNumber() - 10;
            for (int n : { 45, 52, 57, 61, 64, 67, 69 })
                shifted += original == n ? 1 : 0;
        }
    OFX_CHECK (ons >= 8 && shifted >= ons - 1);
    OFX_CHECK (channels.size() >= 5);
    for (int c : channels)
        OFX_CHECK (c >= 1 && c <= 6);
}

OFX_TEST (audio_path)
{
    const double fs = ofxtest::sampleRate();
    const auto x = phrase (fs);
    ofxtest::Rig<Plugin> rig;
    std::vector<float> out;
    play (rig, x, { 512 }, {}, &out);
    const int latency = rig.proc.getLatencySamples();
    double diff = 0.0;
    for (size_t i = (size_t) latency; i < x.size(); ++i)
        diff = std::max (diff, (double) std::abs (out[i] - x[i - (size_t) latency]));
    OFX_CHECK (diff < 1.0e-7);
    rig.set (ids::audio, 1.0f);
    out.clear();
    play (rig, x, { 512 }, {}, &out);
    double peak = 0.0;
    for (size_t i = (size_t) (0.05 * fs); i < out.size(); ++i)
        peak = std::max (peak, (double) std::abs (out[i]));
    OFX_CHECK (peak == 0.0);
}

OFX_TEST (exported_file_matches_the_events)
{
    const double fs = ofxtest::sampleRate();
    ofxtest::Rig<Plugin> rig;
    // Studio sends at onset + latency; Live sends as soon as it knows, and the file keeps the onset
    rig.set (ids::response, (float) ofx::a2m::kStudio);
    rig.proc.prepareToPlay (fs, 4096); // the new latency, taken at once
    auto x = phrase (fs);
    x.resize (x.size() + (size_t) fs, 0.0f);
    const auto list = play (rig, x);
    const int latency = rig.proc.getLatencySamples();

    juce::MemoryOutputStream bytes;
    OFX_CHECK (rig.proc.createMidiFile().writeTo (bytes, 0));
    juce::MemoryInputStream in (bytes.getData(), bytes.getDataSize(), false);
    juce::MidiFile file;
    OFX_CHECK (file.readFrom (in));
    OFX_CHECK (file.getNumTracks() == 1 && file.getTimeFormat() == 960);

    std::vector<std::pair<double, int>> sent, stored;
    for (const auto& m : list)
        if (m.midi.isNoteOnOrOff())
            sent.push_back ({ (double) (m.sample - latency) / fs, (m.midi.isNoteOn() ? 1000 : 0) + m.midi.getNoteNumber() });
    double tempo = 0.0;
    for (const auto* e : *file.getTrack (0))
    {
        if (e->message.isTempoMetaEvent())
            tempo = e->message.getTempoSecondsPerQuarterNote();
        if (e->message.isNoteOnOrOff())
            stored.push_back ({ e->message.getTimeStamp() / 960.0 * 0.5,
                                (e->message.isNoteOn() ? 1000 : 0) + e->message.getNoteNumber() });
    }
    OFX_CHECK_NEAR (tempo, 0.5, 1.0e-6);
    OFX_CHECK (sent.size() == stored.size() && sent.size() >= 16);
    std::sort (sent.begin(), sent.end());
    std::sort (stored.begin(), stored.end());
    bool same = sent.size() == stored.size();
    for (size_t i = 0; same && i < sent.size(); ++i)
        same = sent[i].second == stored[i].second && std::abs (sent[i].first - stored[i].first) < 0.002;
    OFX_CHECK (same);

    // quantised: the note starts move to the grid, lengths stay
    rig.set (ids::quantise, 3.0f); // eighths
    const auto snapped = rig.proc.createMidiFile();
    for (const auto* e : *snapped.getTrack (0))
        if (e->message.isNoteOn())
            OFX_CHECK (std::abs (std::fmod (e->message.getTimeStamp() + 240.0, 480.0) - 240.0) < 1.0);

    // a new take starts empty
    rig.proc.clearTake();
    play (rig, std::vector<float> (2048, 0.0f));
    int left = 0;
    const auto empty = rig.proc.createMidiFile();
    for (const auto* e : *empty.getTrack (0))
        left += e->message.isNoteOnOrOff() ? 1 : 0;
    OFX_CHECK (left == 0);
}

OFX_TEST (chord_names)
{
    auto name = [] (std::vector<int> notes)
    { return ofx::a2m::chordName (notes, [] (int pc) { return juce::String (ofx::a2m::pitchClassName (pc)); }); };
    OFX_CHECK (name ({}) == "");
    OFX_CHECK (name ({ 45 }) == "A2");
    OFX_CHECK (name ({ 45, 52, 57, 61, 64 }) == "A");
    OFX_CHECK (name ({ 40, 47, 52, 55, 59, 64 }) == "Em");
    OFX_CHECK (name ({ 40, 47, 52 }) == "E5");
    OFX_CHECK (name ({ 43, 47, 50, 55, 59, 65 }) == "G7");
    OFX_CHECK (name ({ 48, 52, 55, 59 }) == "Cmaj7");
    OFX_CHECK (name ({ 45, 52, 55, 60 }) == "Am7");
    OFX_CHECK (name ({ 50, 55, 57 }) == "Dsus4");
    OFX_CHECK (name ({ 50, 52, 57 }) == "Dsus2");
    OFX_CHECK (name ({ 47, 50, 53 }) == "Bdim");
    OFX_CHECK (name ({ 48, 52, 56 }) == "Caug");
    OFX_CHECK (name ({ 48, 52, 55, 62 }) == "Cadd9");
    OFX_CHECK (name ({ 52, 57, 61 }) == "A/E");
}

OFX_TEST (cpu)
{
    if (ofxtest::skipCpuCheck())
        return;
    const double fs = ofxtest::sampleRate();
    std::mt19937 rng (4);
    std::vector<Pluck> p;
    for (int i = 0; i < 10; ++i)
        strum (p, 0.1 + 0.6 * i, { 40, 47, 52, 56, 59, 64 }, 0.012, 0.6, rng);
    const auto x = render (fs, 6.0, p, -10.0);
    for (float mode : { 0.0f, 1.0f })
      for (float response : { 0.0f, 1.0f })
      {
        double best = 1.0e9;
        for (int run = 0; run < 2; ++run)
        {
            ofxtest::Rig<Plugin> rig;
            rig.set (ids::mode, mode);
            rig.set (ids::response, response);
            rig.proc.prepareToPlay (fs, 512);
            const double t0 = juce::Time::getMillisecondCounterHiRes();
            play (rig, x, { 256 });
            best = std::min (best, juce::Time::getMillisecondCounterHiRes() - t0);
        }
        const double load = best / 1000.0 / 6.0 * 100.0;
        std::printf ("    %s %s cpu at %.0f Hz: %.2f %%\n", mode > 0 ? "poly" : "mono", response > 0 ? "studio" : "live", fs, load);
        if (fs <= 48000.0)
            OFX_CHECK (load <= (response > 0.0f ? 40.0 : 20.0)); // guards against runaway cost, on slow servers too
    }
}

// What a host does between two renders of the same project must not change what comes out of the next one.
OFX_TEST (every_run_like_the_first)
{
    const double fs = ofxtest::sampleRate();
    std::vector<Pluck> p;
    for (int i = 0; i < 4; ++i)
        p.push_back ({ 0.3 + 0.45 * i, 45 + 4 * i, 0.35, 0.9, 0.2 });
    p.push_back ({ 2.1, 52, 2.0, 0.9, 0.2 }); // still sounding at the stop
    const auto x = render (fs, 2.6, p, -8.0);

    using Sent = std::vector<std::pair<std::int64_t, int>>;
    const auto noteList = [] (const std::vector<Message>& list)
    {
        Sent out;
        for (const auto& m : list)
            if (m.midi.isNoteOnOrOff())
                out.push_back ({ m.sample, (m.midi.isNoteOn() ? 1000 : 0) + m.midi.getNoteNumber() });
        return out;
    };

    for (float mode : { 0.0f, 1.0f })
      for (float response : { 0.0f, 1.0f })
        for (float timing : { 1.0f, 2.0f })
          for (float instrument : { 0.0f, 1.0f })
          {
              ofxtest::Rig<Plugin> rig;
              rig.set (ids::mode, mode);
              rig.set (ids::response, response);
              rig.set (ids::midiTiming, timing);
              rig.set (ids::instrument, instrument);
              juce::AudioBuffer<float> buffer (2, 512);
              juce::MidiBuffer midi;
              Sent first;
              for (int run = 0; run < 4; ++run)
              {
                  Validity v;
                  std::vector<Message> closing;
                  const auto block = [&] (bool bypassed, int size)
                  {
                      buffer.setSize (2, size, false, false, true);
                      buffer.clear();
                      midi.clear();
                      if (bypassed)
                          rig.proc.processBlockBypassed (buffer, midi);
                      else
                          rig.proc.processBlock (buffer, midi);
                  };
                  if (run == 1) // stop, new settings and back, start
                  {
                      rig.proc.releaseResources();
                      rig.set (ids::response, 1.0f - response);
                      block (false, 0);
                      rig.set (ids::response, response);
                  }
                  if (run == 2)
                  {
                      rig.proc.reset();
                      block (true, 512);
                      block (false, 0);
                      rig.proc.reset();
                      rig.proc.reset();
                  }
                  rig.proc.setNonRealtime (run != 0);
                  rig.proc.prepareToPlay (fs, 4096);
                  if (run == 3) // reset after prepare, before and between the first (silent) blocks
                  {
                      rig.proc.reset();
                      block (false, 64);
                      rig.proc.reset();
                  }
                  else
                      rig.proc.reset();
                  auto list = play (rig, x, { 64, 1, 700, 0, 2048, 33 });
                  const auto notes = noteList (list);
                  if (run == 0)
                      first = notes;
                  else if (run == 3) // 64 samples of silence went in first, outside what is counted
                      OFX_CHECK (notes.size() == first.size());
                  else
                      OFX_CHECK (notes == first);
                  // the stop: what still sounds is ended by the next block
                  v.feed (list);
                  rig.proc.reset();
                  block (false, 512);
                  for (const auto m : midi)
                  {
                      OFX_CHECK (m.samplePosition < 512);
                      closing.push_back ({ (std::int64_t) x.size() + m.samplePosition + (std::int64_t) fs, m.getMessage() });
                  }
                  v.feed (closing);
                  OFX_CHECK (v.valid && v.hanging() == 0);
              }
              int ons = 0;
              for (const auto& n : first)
                  ons += n.second >= 1000 ? 1 : 0;
              OFX_CHECK (ons >= (instrument > 0.0f ? 1 : 4));
          }
}

// Pictures of the editor with something on the piano roll, only when OFX_SNAPSHOT_DIR is set.
OFX_TEST (pictures)
{
    const auto dir = juce::SystemStats::getEnvironmentVariable ("OFX_SNAPSHOT_DIR", {});
    if (dir.isEmpty())
        return;
    const double fs = ofxtest::sampleRate();
    ofxtest::Rig<Plugin> rig;
    std::mt19937 rng (6);
    std::vector<Pluck> p;
    strum (p, 0.3, { 45, 52, 57, 61, 64 }, 0.012, 1.0, rng);
    p.push_back ({ 1.6, 64, 0.3, 0.5, 0.2 });
    p.push_back ({ 2.0, 67, 0.3, 0.7, 0.2 });
    p.push_back ({ 2.4, 69, 0.5, 0.9, 0.2 });
    strum (p, 3.2, { 50, 57, 62, 66 }, 0.012, 1.0, rng);
    strum (p, 4.6, { 40, 47, 52, 56, 59, 64 }, 0.012, 1.0, rng);
    play (rig, render (fs, 5.4, p, -9.0));
    auto& t = ofx::core::Translations::get();
    for (auto language : { ofx::Language::English, ofx::Language::Italian })
        for (int percent : { 100, 75 })
        {
            t.setLanguage (language, false);
            const auto image = ofxtest::renderEditor (rig, 980 * percent / 100, 700 * percent / 100);
            const auto file = juce::File (dir).getChildFile (juce::String ("AudioToMIDI_") + (language == ofx::Language::Italian ? "it_" : "en_")
                                                             + juce::String (percent) + ".png");
            file.getParentDirectory().createDirectory();
            file.deleteFile();
            juce::FileOutputStream stream (file);
            OFX_CHECK (stream.openedOk() && juce::PNGImageFormat().writeImageToStream (image, stream));
        }
    t.setLanguage (ofx::Language::English, false);
}
