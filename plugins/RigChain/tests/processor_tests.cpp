// OfficinaFX Rig Chain - tests of the processor, the chain editing, the files and the editor. GPLv3.
// The .nam models are made here (linear, one weight); no third-party material.
#include <ofx/test/ProcessorTests.h>

#include <DelayPedal.h>
#include <DynPedals2.h>
#include <PedalBox.h>
#include <RigChainEditor.h>
#include <RigChainProcessor.h>

#include <juce_audio_formats/juce_audio_formats.h>

#include <ofx/dsp/PitchDetector.h>
#include <ofx/dsp/SvfFilter.h>

#include <chrono>
#include <map>
#include <thread>

using namespace ofx::rigchain;
using ofxtest::Signal;
using Rig = ofxtest::Rig<RigChainProcessor>;
using ofx::rig::SlotStatus;

namespace
{
struct TempFolder
{
    juce::File folder = juce::File::getSpecialLocation (juce::File::tempDirectory)
                            .getChildFile ("ofx_rigchain_tests_" + juce::Uuid().toString());
    TempFolder() { folder.createDirectory(); }
    ~TempFolder() { folder.deleteRecursively(); }

    juce::File model (const juce::String& name, float gain, int rate = (int) ofxtest::sampleRate()) const
    {
        const auto f = folder.getChildFile (name);
        f.replaceWithText ("{\"version\":\"0.5.4\",\"architecture\":\"Linear\",\"config\":{\"receptive_field\":1,\"bias\":false},"
                           "\"weights\":["
                           + juce::String (gain, 6) + "],\"metadata\":{\"loudness\":-18.0},\"sample_rate\":" + juce::String (rate) + "}");
        return f;
    }

    juce::File impulseFile (const juce::String& name, const Signal& h) const
    {
        const auto f = folder.getChildFile (name);
        juce::AudioBuffer<float> b (1, (int) h.size());
        for (int i = 0; i < (int) h.size(); ++i)
            b.setSample (0, i, h[(size_t) i]);
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatWriter> writer (wav.createWriterFor (new juce::FileOutputStream (f), ofxtest::sampleRate(), 1, 32, {}, 0));
        writer->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
        return f;
    }
};

void insert (Rig& rig, int position, int type)
{
    rig.proc.insertPedal (position, type);
}

/** Loads the files and prepares again, so that types and models are in place from the first sample. */
void settle (Rig& rig)
{
    OFX_CHECK (rig.proc.waitUntilLoaded());
    rig.proc.prepareToPlay (ofxtest::sampleRate(), 4096);
}

double toneGain (Rig& rig)
{
    const auto in = ofxtest::sine (ofxtest::samples (0.5), 500.0, -20.0);
    const auto out = rig.run (in);
    const size_t from = (size_t) ofxtest::samples (0.3);
    double a = 0.0, b = 0.0;
    for (size_t i = from; i < in.size(); ++i)
    {
        a += (double) out.l[i] * out.l[i];
        b += (double) in[i] * in[i];
    }
    return std::sqrt (a / b);
}

void latencyChain (Rig& rig, const TempFolder& temp)
{
    rig.proc.setAmpFile (temp.model ("amp.nam", 1.0f, 48000)); // another rate than the host: resampled
    insert (rig, 2, Overdrive);
    rig.set ("pre3.on", 0.0f);
    settle (rig);
}
} // namespace

// ---------------------------------------------------------------- the ARCHITECTURE minimum
OFX_TEST (fuzz)
{
    ofxtest::FuzzOptions o;
    o.blocks = 250;
    o.bound = 4000.0f; // every knob at its end: two sections of boost, EQ and amp gains add up
    ofxtest::checkFuzz<RigChainProcessor> (o);
}
OFX_TEST (state) { ofxtest::checkStateRoundTrip<RigChainProcessor>(); }
OFX_TEST (mono) { ofxtest::checkMonoSwitch<RigChainProcessor>(); }
OFX_TEST (translations) { ofxtest::checkTranslations<RigChainProcessor>(); }
OFX_TEST (parameter_text) { ofxtest::checkParameterText<RigChainProcessor>(); }
OFX_TEST (presets_process) { ofxtest::checkPresetsProcess<RigChainProcessor>(); }
OFX_TEST (editor_renders) { ofxtest::checkEditorRenders<RigChainProcessor>(); }

OFX_TEST (reset_and_block_sizes)
{
    const std::function<void (Rig&)> setup = [] (Rig& rig)
    {
        insert (rig, 0, Compressor);
        insert (rig, 1, Overdrive);
        insert (rig, kPlaces, Chorus);
        insert (rig, kPlaces + 1, Delay);
        insert (rig, kPlaces + 2, Reverb);
        settle (rig);
    };
    ofxtest::checkResetClearsState<RigChainProcessor> (setup);
    ofxtest::checkBlockSizeIndependence<RigChainProcessor> (setup);
}

OFX_TEST (latency_and_bypass)
{
    TempFolder temp;
    const std::function<void (Rig&)> setup = [&temp] (Rig& rig) { latencyChain (rig, temp); };
    {
        Rig rig;
        setup (rig);
        std::printf ("    latency with a 48 kHz amp model and a switched off overdrive: %d\n", rig.proc.getLatencySamples());
        OFX_CHECK (rig.proc.getLatencySamples() > 60 || ofxtest::sampleRate() == 48000.0);
        const int latency = rig.proc.getLatencySamples();
        for (const char* id : { "pre3.on", "ampOn" })
            for (float v : { 1.0f, 0.0f })
            {
                rig.set (id, v);
                rig.run (ofxtest::silence (2000));
                rig.proc.updateLatency();
                OFX_CHECK (rig.proc.getLatencySamples() == latency);
            }
    }
    ofxtest::checkLatencyMatchesImpulse<RigChainProcessor> (setup, 0);
    ofxtest::checkBypass<RigChainProcessor> (setup);
}

// ---------------------------------------------------------------- defaults and laws
OFX_TEST (empty_chain_is_bit_exact)
{
    Rig rig;
    for (int p = 0; p < kPositions; ++p)
        OFX_CHECK (rig.proc.getPedal (p).type == Empty && rig.proc.getPedal (p).on);
    OFX_CHECK (rig.get ("ampOn") == 1.0f && rig.get ("ampGain") == 5.0f && rig.proc.getLatencySamples() == 0);
    const auto l = ofxtest::noise (30000, 0.9f, 1), r = ofxtest::noise (30000, 0.9f, 2);
    const auto out = rig.run (l, r, nullptr, nullptr, 331);
    OFX_CHECK (out.l == l && out.r == r);
}

OFX_TEST (amp_and_pedal_laws)
{
    Rig rig;
    for (auto [knob, db] : { std::pair { 0.0f, -20.0 }, std::pair { 5.0f, 0.0 }, std::pair { 10.0f, 20.0 } })
        for (const char* id : { "ampGain", "ampLevel" })
        {
            rig.set ("ampGain", 5.0f);
            rig.set ("ampLevel", 5.0f);
            rig.set (id, knob);
            OFX_CHECK_NEAR (ofxtest::toDb (toneGain (rig)), db, 0.02);
        }
    OFX_CHECK (rig.proc.getState().getParameter ("ampLevel")->getCurrentValueAsText() == "+20.0 dB");
}

// ---------------------------------------------------------------- files
OFX_TEST (amp_and_nam_pedal_models)
{
    TempFolder temp;
    Rig rig;
    rig.proc.setAmpFile (temp.model ("half.nam", 0.5f));
    settle (rig);
    OFX_CHECK (rig.proc.getAmpFileStatus() == SlotStatus::Ready);
    OFX_CHECK_NEAR (toneGain (rig), 0.5, 0.001);
    rig.set ("ampOn", 0.0f);
    OFX_CHECK_NEAR (toneGain (rig), 1.0, 0.001);
    rig.set ("ampOn", 1.0f);

    insert (rig, kPlaces, NamPedal);
    rig.proc.setPedalFile (kPlaces, temp.model ("quarter.nam", 0.25f));
    settle (rig);
    OFX_CHECK (rig.proc.getPedalFileStatus (kPlaces) == SlotStatus::Ready);
    OFX_CHECK_NEAR (toneGain (rig), 0.125, 0.001);
    rig.set ("loop1.k5", 1.0f); // the level knob: +20 dB
    OFX_CHECK_NEAR (toneGain (rig), 1.25, 0.01);
}

OFX_TEST (cabinet_impulse_or_model)
{
    TempFolder temp;
    Rig rig;
    rig.proc.setCabFile (temp.impulseFile ("cab.wav", { 0.6f, 0.0f, 0.8f }));
    settle (rig);
    OFX_CHECK (rig.proc.getCabFileStatus() == SlotStatus::Ready);
    OFX_CHECK (rig.proc.getLatencySamples() == 0);
    const auto out = rig.run (ofxtest::impulse (4000, 100, 0.5f));
    std::printf ("    cabinet taps %.4f %.4f %.4f\n", out.l[100], out.l[101], out.l[102]);
    OFX_CHECK (std::abs (out.l[100]) > 0.1f);
    OFX_CHECK_NEAR (out.l[102] / out.l[100], 0.8 / 0.6, 0.001);
    OFX_CHECK (std::abs (out.l[101]) < 1.0e-5f);

    rig.proc.setCabFile (temp.model ("cabmodel.nam", 0.5f));
    settle (rig);
    OFX_CHECK (rig.proc.getCabFileStatus() == SlotStatus::Ready);
    OFX_CHECK_NEAR (toneGain (rig), 0.5, 0.001);
    rig.proc.setCabFile ({});
    settle (rig);
    OFX_CHECK_NEAR (toneGain (rig), 1.0, 1.0e-6);
}

OFX_TEST (missing_invalid_and_wrong_type_files)
{
    TempFolder temp;
    Rig rig;
    const auto gone = temp.folder.getChildFile ("gone.nam");
    const auto text = temp.folder.getChildFile ("notes.txt");
    text.replaceWithText ("hello");
    const auto broken = temp.folder.getChildFile ("broken.nam");
    broken.replaceWithText ("{ not a model");
    insert (rig, 0, NamPedal);
    for (const auto& file : { gone, text, broken })
    {
        rig.proc.setPedalFile (0, file);
        rig.proc.setAmpFile (file);
        rig.proc.setCabFile (file);
        settle (rig);
        const auto expected = file == gone ? SlotStatus::Missing : SlotStatus::Invalid;
        OFX_CHECK (rig.proc.getPedalFileStatus (0) == expected);
        OFX_CHECK (rig.proc.getAmpFileStatus() == expected);
        OFX_CHECK (rig.proc.getCabFileStatus() == expected);
        const auto in = ofxtest::noise (8000, 0.5f, 3);
        OFX_CHECK (rig.run (in).l == in);
        OFX_CHECK (rig.proc.getAmpFile() == file); // stays set: the user can change or remove it
    }
}

OFX_TEST (state_with_files_round_trip)
{
    TempFolder temp;
    juce::MemoryBlock block;
    const auto pedal = temp.model ("p.nam", 0.5f), ampModel = temp.model ("a.nam", 0.5f),
               cab = temp.impulseFile ("c.wav", { 1.0f }), gone = temp.folder.getChildFile ("gone.nam");
    {
        Rig rig;
        insert (rig, 3, NamPedal);
        rig.proc.setPedalFile (3, pedal);
        insert (rig, kPlaces + 3, NamPedal);
        rig.proc.setPedalFile (kPlaces + 3, gone);
        rig.proc.setAmpFile (ampModel);
        rig.proc.setCabFile (cab);
        rig.proc.getStateInformation (block);
    }
    Rig other;
    other.proc.setStateInformation (block.getData(), (int) block.getSize());
    settle (other);
    OFX_CHECK (other.proc.getPedalFile (3) == pedal && other.proc.getPedalFile (kPlaces + 3) == gone);
    OFX_CHECK (other.proc.getAmpFile() == ampModel && other.proc.getCabFile() == cab);
    OFX_CHECK (other.proc.getPedalFileStatus (3) == SlotStatus::Ready);
    OFX_CHECK (other.proc.getPedalFileStatus (kPlaces + 3) == SlotStatus::Missing);
    OFX_CHECK (other.proc.getAmpFileStatus() == SlotStatus::Ready && other.proc.getCabFileStatus() == SlotStatus::Ready);
    // two half models and a one tap cabinet, whose level is normalised on a 48 kHz scale
    OFX_CHECK_NEAR (toneGain (other), 0.25 * std::sqrt (48000.0 / ofxtest::sampleRate()), 0.002);

    // presets set the parameters only
    for (int i = 0; i < other.proc.getPresets().getNumFactory(); ++i)
    {
        OFX_CHECK (other.proc.getPresets().loadPreset (i));
        OFX_CHECK (other.proc.getAmpFile() == ampModel && other.proc.getCabFile() == cab && other.proc.getPedalFile (3) == pedal);
    }
}

// ---------------------------------------------------------------- chain editing
OFX_TEST (insert_remove_and_move_keep_values_and_files)
{
    TempFolder temp;
    const auto file = temp.model ("m.nam", 0.5f);
    Rig rig;
    auto& p = rig.proc;
    auto types = [&p] (int first)
    {
        juce::String s;
        for (int i = first; i < first + kDefaultPlaces; ++i)
            s << p.getPedal (i).type << " ";
        return s.trim();
    };
    insert (rig, 0, Overdrive);
    insert (rig, 1, NamPedal);
    insert (rig, 2, Delay);
    rig.set ("pre1.k1", 0.9f);
    rig.set ("pre2.k5", 0.8f);
    rig.set ("pre2.on", 0.0f);
    p.setPedalFile (1, file);
    OFX_CHECK (p.getPedal (2).k[0] == pedalInfo (Delay).knobs[0].def);

    p.removePedal (0);
    OFX_CHECK (types (0) == "19 17 0 0 0 0 0 0");
    OFX_CHECK (p.getPedal (0).file == file && ! p.getPedal (0).on && std::abs (p.getPedal (0).k[4] - 0.8f) < 1.0e-6f);
    OFX_CHECK (p.getPedal (1).file == juce::File() && p.getPedal (1).on);

    OFX_CHECK (p.movePedalBy (0, 1));
    OFX_CHECK (types (0) == "17 19 0 0 0 0 0 0" && p.getPedal (1).file == file && p.getPedal (0).file == juce::File());
    OFX_CHECK (! p.movePedalBy (0, -1) && ! p.movePedalBy (1, 1) && ! p.movePedal (5, 0));

    OFX_CHECK (p.moveToOtherSection (1));
    OFX_CHECK (types (0) == "17 0 0 0 0 0 0 0" && types (kPlaces) == "19 0 0 0 0 0 0 0");
    OFX_CHECK (p.getPedal (kPlaces).file == file && ! p.getPedal (kPlaces).on && std::abs (p.getPedal (kPlaces).k[4] - 0.8f) < 1.0e-6f);
    OFX_CHECK (p.getPedalFile (1) == juce::File());

    insert (rig, kPlaces + 1, Fuzz);
    insert (rig, kPlaces + 2, Boost);
    OFX_CHECK (p.movePedal (kPlaces + 2, kPlaces));
    OFX_CHECK (types (kPlaces) == "4 19 7 0 0 0 0 0" && p.getPedal (kPlaces + 1).file == file);
    OFX_CHECK (p.movePedal (kPlaces, kPlaces + 7)); // dropped far right: after the last pedal
    OFX_CHECK (types (kPlaces) == "19 7 4 0 0 0 0 0");
    OFX_CHECK (p.movePedal (kPlaces + 1, 0)); // across the sections, before the delay
    OFX_CHECK (types (0) == "7 17 0 0 0 0 0 0" && types (kPlaces) == "19 4 0 0 0 0 0 0");

    for (int i = 0; i < kDefaultPlaces; ++i)
        insert (rig, i, Boost);
    OFX_CHECK (! p.movePedal (kPlaces, 3)); // full section: nothing changes
    OFX_CHECK (types (kPlaces) == "19 4 0 0 0 0 0 0");
    p.insertPedal (kPlaces, Tuner); // replace
    OFX_CHECK (p.getPedal (kPlaces).file == juce::File() && p.getPedal (kPlaces).on);
}

OFX_TEST (latency_follows_types_and_files_live)
{
    TempFolder temp;
    Rig rig;
    auto playUntil = [&rig] (int wanted)
    {
        for (int i = 0; i < 1000; ++i)
        {
            rig.run (ofxtest::silence (480));
            rig.proc.updateLatency(); // the timer's job
            if (rig.proc.getLatencySamples() == wanted)
                return true;
            std::this_thread::sleep_for (std::chrono::milliseconds (2));
        }
        return false;
    };
    insert (rig, 0, Overdrive);
    OFX_CHECK (playUntil (60));
    insert (rig, kPlaces + 1, Distortion);
    OFX_CHECK (playUntil (120));
    rig.proc.removePedal (0);
    OFX_CHECK (playUntil (60));
    rig.proc.removePedal (kPlaces + 1);
    OFX_CHECK (playUntil (0));
    if (ofxtest::sampleRate() != 48000.0)
    {
        rig.proc.setAmpFile (temp.model ("r.nam", 1.0f, 48000));
        OFX_CHECK (rig.proc.waitUntilLoaded());
        rig.run (ofxtest::silence (4800));
        rig.proc.updateLatency();
        const int d = rig.proc.getLatencySamples();
        OFX_CHECK (d > 0);
        rig.proc.setAmpFile ({});
        OFX_CHECK (playUntil (0));
    }
}

OFX_TEST (types_change_under_processing)
{
    TempFolder temp;
    const auto file = temp.model ("t.nam", 0.5f);
    Rig rig;
    std::mt19937 rng (5);
    bool finite = true;
    for (int i = 0; i < 600 && finite; ++i)
    {
        const int position = (int) (rng() % kPositions), type = (int) (rng() % kNumPedalTypes);
        if (i % 3 == 0)
            rig.set (ids::type (position).toRawUTF8(), (float) type); // host automation
        if (i % 17 == 0)
            rig.proc.setPedalFile (position, i % 34 == 0 ? file : juce::File());
        if (i % 41 == 0)
            rig.proc.setAmpFile (i % 82 == 0 ? file : juce::File());
        rig.proc.setNonRealtime (i % 100 > 80);
        const auto in = ofxtest::sine (256, 220.0, -20.0);
        const auto out = rig.run (in, 256);
        finite = ofxtest::isBounded (out.l, 100.0f);
        if (i % 4 == 0)
            std::this_thread::sleep_for (std::chrono::milliseconds (1));
    }
    OFX_CHECK (finite);
}

// ---------------------------------------------------------------- CPU
OFX_TEST (cpu_full_chain)
{
    TempFolder temp;
    Rig rig (false, 128);
    const int types[2 * kDefaultPlaces] = { Tuner, NoiseGate, Compressor, Boost, Overdrive, Distortion, Fuzz, Wah,
                                    Octaver, Equalizer, Chorus, Flanger, Phaser, Delay, Reverb, NamPedal };
    rig.proc.setPlaces (1, kDefaultPlaces + 1); // the delay takes two
    for (int i = 0; i < 2 * kDefaultPlaces; ++i)
        insert (rig, i < kDefaultPlaces ? i : kPlaces + i - kDefaultPlaces, types[i]);
    rig.proc.setPedalFile (kPlaces + 7, temp.model ("n.nam", 1.0f));
    rig.proc.setAmpFile (temp.model ("a.nam", 1.0f));
    rig.proc.setCabFile (temp.impulseFile ("long.wav", ofxtest::noise (ofxtest::samples (1.0), 0.1f, 8)));
    OFX_CHECK (rig.proc.waitUntilLoaded());
    rig.proc.prepareToPlay (ofxtest::sampleRate(), 128);
    const auto in = ofxtest::noise (ofxtest::samples (2.0), 0.2f, 9);
    if (ofxtest::skipCpuCheck())
        return;
    double load = 1.0e9; // best of 3: other programs only add time
    for (int i = 0; i < 3; ++i)
    {
        const auto start = std::chrono::steady_clock::now();
        rig.run (in, 128);
        load = std::min (load, std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count() / 2.0);
    }
    std::printf ("    cpu: 16 pedals + amp + 1 s cabinet IR, blocks of 128: %.1f %% of real time\n", 100.0 * load);
    OFX_CHECK (load < 2.0); // a guard against runaway cost, not the target
}

// ---------------------------------------------------------------- editor
OFX_TEST (editor_tap_drop_and_pictures)
{
    TempFolder temp;
    const auto dir = juce::SystemStats::getEnvironmentVariable ("OFX_SNAPSHOT_DIR", {});
    Rig rig;
    auto picture = [&] (const juce::String& name, RigChainEditor& editor)
    {
        editor.refresh();
        const auto image = editor.createComponentSnapshot (editor.getLocalBounds(), true, 1.0f);
        OFX_CHECK (image.getWidth() == 1120 && image.getHeight() == 720);
        if (dir.isEmpty())
            return;
        const auto file = juce::File (dir).getChildFile (name);
        file.deleteFile();
        juce::FileOutputStream stream (file);
        if (stream.openedOk())
            juce::PNGImageFormat().writeImageToStream (image, stream);
    };
    {
        std::unique_ptr<juce::AudioProcessorEditor> base (rig.proc.createEditor());
        picture ("rigchain_empty.png", dynamic_cast<RigChainEditor&> (*base));
    }

    rig.proc.setPlaces (0, kDefaultPlaces + 1); // the delay takes two
    rig.proc.setPlaces (1, kDefaultPlaces + 1);
    const int pre[] = { Tuner, Compressor, Overdrive, Wah, NamPedal, Equalizer, Delay };
    const int loop[] = { Chorus, Flanger, Phaser, Tremolo, Delay, Reverb, Vibe, Octaver };
    for (int i = 0; i < 7; ++i)
        insert (rig, i, pre[i]);
    for (int i = 0; i < 8; ++i)
        insert (rig, kPlaces + i, loop[i]);
    rig.set ("pre3.on", 0.0f);
    rig.proc.setPedalFile (4, temp.model ("Crunchy boutique pedal.nam", 1.0f));
    rig.proc.setAmpFile (temp.model ("My clean amp with a long name.nam", 1.0f));
    rig.proc.setCabFile (temp.folder.getChildFile ("cabinet 4x12 gone.wav"));
    settle (rig);
    rig.run (ofxtest::sine (ofxtest::samples (0.5), 110.3, -20.0));

    std::unique_ptr<juce::AudioProcessorEditor> base (rig.proc.createEditor());
    auto& editor = dynamic_cast<RigChainEditor&> (*base);
    picture ("rigchain_full.png", editor);
    ofx::core::Translations::get().setLanguage (ofx::Language::Italian, false);
    editor.refresh();
    ofx::core::Translations::get().dispatchPendingMessages();
    picture ("rigchain_full_it.png", editor);
    ofx::core::Translations::get().setLanguage (ofx::Language::English, false);
    ofx::core::Translations::get().dispatchPendingMessages();

    // two taps half a second apart set a 500 ms beat and leave the host tempo
    rig.set ("pre7.k2", 1.0f);
    editor.getBox (6).tap (1000.0);
    editor.getBox (6).tap (1500.0);
    OFX_CHECK_NEAR (knobValue (pedalInfo (Delay).knobs[0], rig.get ("pre7.k1")), 500.0, 1.0);
    OFX_CHECK (rig.get ("pre7.k2") == 0.0f);

    // drag and drop from the send / return onto the second box before the amp
    OFX_CHECK (editor.getBox (1).isInterestedInDragSource ({ "rigpedal:" + juce::String (kPlaces + 5), nullptr, {} }));
    editor.getBox (1).itemDropped ({ "rigpedal:" + juce::String (kPlaces + 5), nullptr, {} });
    OFX_CHECK (rig.proc.getPedal (1).type == Reverb && rig.proc.getPedal (2).type == Compressor);
    OFX_CHECK (editor.getBox (1).getType() == Reverb);

    // the added pedals with the most knobs and the longest names
    const int added[2][8] = { { HighGain, Preamp, EnvFilter, StepFilter, GraphicEq, ParametricEq, GuitarSynth, MultiDelay },
                              { GrainDelay, Harmonizer, NoiseReducer, MultiComp, Shimmer, Stutter, BassDrive, Doubler } };
    for (int i = 0; i < 8; ++i)
    {
        insert (rig, i, added[0][i]);
        insert (rig, kPlaces + i, added[1][i]);
    }
    settle (rig);
    rig.run (ofxtest::sine (ofxtest::samples (0.2), 110.3, -20.0));
    picture ("rigchain_new.png", editor);
    ofx::core::Translations::get().setLanguage (ofx::Language::Italian, false);
    ofx::core::Translations::get().dispatchPendingMessages();
    picture ("rigchain_new_it.png", editor);
    ofx::core::Translations::get().setLanguage (ofx::Language::English, false);
    ofx::core::Translations::get().dispatchPendingMessages();
}

/** Every popup menu is a child of the editor and lies inside it, at every window size. Nothing is put on
    the screen; with OFX_SNAPSHOT_DIR the open menus are saved as pictures. */
OFX_TEST (editor_menus_stay_inside_the_window)
{
    const auto dir = juce::SystemStats::getEnvironmentVariable ("OFX_SNAPSHOT_DIR", {});
    Rig rig;
    rig.proc.setPlaces (1, 16);
    insert (rig, 0, GuitarSynth);
    insert (rig, 2, Fuzz);
    insert (rig, kPlaces + 0, Delay);
    insert (rig, kPlaces + 1, SustainFuzz);
    insert (rig, kPlaces + 2, Wah);
    insert (rig, kPlaces + 3, Phaser);
    insert (rig, kPlaces + 4, RawDrive);
    insert (rig, kPlaces + 5, RawDist);
    insert (rig, kPlaces + 6, ClearDrive);
    insert (rig, kPlaces + 7, Octaver);
    settle (rig);
    std::unique_ptr<juce::AudioProcessorEditor> base (rig.proc.createEditor());
    auto& editor = dynamic_cast<RigChainEditor&> (*base);
    editor.setSize (1120, 720);
    editor.refresh();

    auto open = [&] (const juce::String& name, int scale, const std::function<void()>& show, int group)
    {
        std::vector<juce::Component*> before;
        for (auto* c : editor.getChildren())
            before.push_back (c);
        const auto added = [&]
        {
            std::vector<juce::Component*> menus;
            for (auto* c : editor.getChildren())
                if (std::find (before.begin(), before.end(), c) == before.end())
                    menus.push_back (c);
            return menus;
        };
        show();
        auto menus = added();
        OFX_CHECK (! menus.empty());
        if (group >= 0 && ! menus.empty())
        {
            auto* menu = menus.front();
            for (int i = 0; i <= group; ++i)
                menu->keyPressed (juce::KeyPress (juce::KeyPress::downKey));
            menu->keyPressed (juce::KeyPress (juce::KeyPress::rightKey));
            menus = added();
            OFX_CHECK (menus.size() == 2);
        }
        for (auto* menu : menus)
        {
            if (! editor.getLocalBounds().contains (menu->getBounds()))
                std::printf ("    %s at %d %%: menu %s outside %s\n", name.toRawUTF8(), scale, menu->getBounds().toString().toRawUTF8(),
                             editor.getLocalBounds().toString().toRawUTF8());
            OFX_CHECK (editor.getLocalBounds().contains (menu->getBounds()));
        }
        if (dir.isNotEmpty())
        {
            const auto file = juce::File (dir).getChildFile ("menu_" + name + "_" + juce::String (scale) + ".png");
            file.deleteFile();
            juce::FileOutputStream stream (file);
            if (stream.openedOk())
                juce::PNGImageFormat().writeImageToStream (editor.createComponentSnapshot (editor.getLocalBounds()), stream);
        }
        juce::PopupMenu::dismissAllActiveMenus();
        for (auto* menu : added())
            editor.removeChildComponent (menu);
    };

    for (int scale : { 75, 100, 150 })
    {
        editor.setSize (1120 * scale / 100, 720 * scale / 100);
        editor.refresh();
        open ("add", scale, [&] { editor.getBox (kPlaces + 8).showMenu(); }, -1);
        for (int group = 0; group < 8; ++group)
            open ("add_group" + juce::String (group), scale, [&] { editor.getBox (kPlaces + 8).showMenu(); }, group);
        open ("replace", scale, [&] { editor.getBox (kPlaces + 2).showMenu(); }, -1);
        open ("division", scale, [&] { editor.getBox (kPlaces).showDivisionMenu(); }, -1);
        open ("places", scale, [&] { editor.showPlacesMenu (1); }, -1);
        open ("synth_wave", scale, [&] { editor.getBox (0).showChoiceMenu (15); }, -1);
    }
    for (int section = 0; section < 2; ++section)
        rig.proc.setPlaces (section, 16);
    editor.setSize (1120, 720);
    editor.refresh();
    auto save = [&] (const juce::String& name)
    {
        if (dir.isEmpty())
            return;
        const auto file = juce::File (dir).getChildFile (name);
        file.deleteFile();
        juce::FileOutputStream stream (file);
        if (stream.openedOk())
            juce::PNGImageFormat().writeImageToStream (editor.createComponentSnapshot (editor.getLocalBounds()), stream);
    };
    save ("rows_delay_synth.png");
    editor.reveal (kPlaces + 15);
    save ("rows_scrolled.png");
    editor.choosePlaces (1, 9);
    OFX_CHECK (rig.proc.getPlaces (1) == 9); // the pedals fit
    rig.proc.setPlaces (0, 16);
    for (int i = 0; i < 12; ++i)
        insert (rig, i, Boost);
    editor.refresh();
    editor.choosePlaces (0, 8);
    OFX_CHECK (editor.isNoticeShown() && rig.proc.getPlaces (0) == 16);
    save ("notice.png");
    ofx::core::Translations::get().setLanguage (ofx::Language::Italian, false);
    ofx::core::Translations::get().dispatchPendingMessages();
    editor.choosePlaces (0, 8);
    save ("notice_it.png");
    ofx::core::Translations::get().setLanguage (ofx::Language::English, false);
    ofx::core::Translations::get().dispatchPendingMessages();
}

// ---------------------------------------------------------------- version button and the wide rotary
namespace
{
/** The knobs of a box that are shown, by their captions. */
std::map<juce::String, juce::Rectangle<int>> shownKnobs (PedalBox& box)
{
    std::map<juce::String, juce::Rectangle<int>> found;
    for (auto* child : box.getChildren())
        if (auto* knob = dynamic_cast<PedalKnob*> (child); knob != nullptr && knob->isVisible())
            found[knob->getCaption()] = knob->getBounds();
    return found;
}
} // namespace

/** A right click on a knob, or on its texts, opens a field for typing its value. */
OFX_TEST (right_click_types_the_value_of_a_knob)
{
    Rig rig;
    OFX_CHECK (rig.proc.insertPedal (0, Delay) && rig.proc.insertPedal (1, MultibandDelay) && rig.proc.insertPedal (2, Wah));
    std::unique_ptr<juce::AudioProcessorEditor> base (rig.proc.createEditor());
    auto& editor = dynamic_cast<RigChainEditor&> (*base);
    editor.setVisible (true);
    editor.setSize (1120, 720);
    editor.refresh();
    int opened = 0;
    for (int place : { 0, 1, 2 })
    {
        auto& box = editor.getBox (place);
        for (auto* child : juce::Array<juce::Component*> (box.getChildren()))
        {
            auto* knob = dynamic_cast<PedalKnob*> (child);
            if (knob == nullptr || ! knob->isVisible())
                continue;
            for (juce::Component* target : { (juce::Component*) knob->getChildComponent (0), (juce::Component*) knob })
            {
                const auto at = target->getLocalBounds().getCentre().toFloat();
                const auto now = juce::Time::getCurrentTime();
                const auto shown = knob->getValueText();
                const juce::MouseEvent e (juce::Desktop::getInstance().getMainMouseSource(), at,
                                          juce::ModifierKeys (juce::ModifierKeys::rightButtonModifier), 0.5f, 0.0f, 0.0f, 0.0f, 0.0f,
                                          target, target, now, at, now, 1, false);
                target->mouseDown (e);
                auto* field = knob->getEntry().getEditor();
                OFX_CHECK (knob->getEntry().isOpen() && field != nullptr);
                if (field == nullptr)
                    return;
                OFX_CHECK (field->getText() == shown && field->getWidth() >= 56 && box.getLocalBounds().contains (field->getBounds()));
                const auto dir = juce::SystemStats::getEnvironmentVariable ("OFX_SNAPSHOT_DIR", {});
                if (dir.isNotEmpty() && place == 1 && opened == 14)
                {
                    const auto file = juce::File (dir).getChildFile ("rig_typing.png");
                    file.deleteFile();
                    juce::FileOutputStream stream (file);
                    juce::PNGImageFormat().writeImageToStream (editor.createComponentSnapshot (editor.getLocalBounds(), true, 2.0f), stream);
                }
                target->mouseUp (e);
                OFX_CHECK (knob->getEntry().isOpen() && knob->getValueText() == shown);
                field->onEscapeKey();
                OFX_CHECK (! knob->getEntry().isOpen());
                ++opened;
            }
        }
    }
    OFX_CHECK (opened > 30);
    for (auto* child : editor.getBox (0).getChildren())
        if (auto* knob = dynamic_cast<PedalKnob*> (child); knob != nullptr && knob->getCaption() == "Time")
        {
            knob->openEntry();
            knob->getEntry().getEditor()->setText ("250", false);
            knob->getEntry().getEditor()->onReturnKey();
            OFX_CHECK (knob->getValueText() == "250 ms");
            OFX_CHECK_NEAR (knobValue (pedalInfo (Delay).knobs[0], rig.proc.getPedal (0).k[0]), 250.0f, 0.1);
            knob->applyText ("nothing");
            OFX_CHECK (knob->getValueText() == "250 ms");
        }
}

OFX_TEST (sustain_fuzz_version_is_a_button_and_the_knobs_leave_no_hole)
{
    Rig rig;
    OFX_CHECK (rig.proc.insertPedal (0, SustainFuzz));
    std::unique_ptr<juce::AudioProcessorEditor> base (rig.proc.createEditor());
    auto& editor = dynamic_cast<RigChainEditor&> (*base);
    editor.refresh();
    auto& box = editor.getBox (0);
    auto knobs = shownKnobs (box);
    OFX_CHECK (knobs.size() == 3 && knobs.count ("Sustain") && knobs.count ("Tone") && knobs.count ("Level"));
    OFX_CHECK (knobs["Tone"].getX() == knobs["Sustain"].getRight() && knobs["Tone"].getY() == knobs["Sustain"].getY());
    OFX_CHECK (knobs["Level"].getX() == knobs["Sustain"].getX() && knobs["Level"].getY() == knobs["Sustain"].getBottom());
    auto& button = box.getTypeButton();
    OFX_CHECK (button.isVisible() && button.getButtonText() == "Classic '78");
    for (int v = 0; v < 4; ++v) // the four stored steps
    {
        rig.proc.setKnob (0, 3, (float) v / 3.0f);
        editor.refresh();
        OFX_CHECK (button.getButtonText() == stepNames (pedalInfo (SustainFuzz).knobs[3])[v]);
    }
    const int before = editor.getNumChildComponents();
    button.onClick();
    OFX_CHECK (editor.getNumChildComponents() == before + 1); // the menu, inside the editor
    juce::PopupMenu::dismissAllActiveMenus();
    for (int entry = 1; entry <= 4; ++entry) // what the menu does with the chosen entry
    {
        box.choose (3, entry);
        editor.refresh();
        OFX_CHECK_NEAR (rig.proc.getPedal (0).k[3], (float) (entry - 1) / 3.0f, 1.0e-5);
        OFX_CHECK (button.getButtonText() == stepNames (pedalInfo (SustainFuzz).knobs[3])[entry - 1]);
    }
}

OFX_TEST (rotary_box_is_wide_and_its_arrows_step_brake_slow_fast)
{
    OFX_CHECK (pedalWidth (Rotary) == 2);
    Rig rig;
    OFX_CHECK (rig.proc.insertPedal (0, Rotary));
    std::unique_ptr<juce::AudioProcessorEditor> base (rig.proc.createEditor());
    auto& editor = dynamic_cast<RigChainEditor&> (*base);
    editor.refresh();
    auto& box = editor.getBox (0);
    OFX_CHECK (box.getWidth() == 232);
    auto knobs = shownKnobs (box);
    OFX_CHECK (knobs.size() == 9 && knobs.count ("Speed") == 0);
    const char* rows[2][5] = { { "Slow", "Fast", "Spin up", "Spin down", "Doppler" }, { "Drive", "Balance", "Distance", "Mix", nullptr } };
    for (int row = 0; row < 2; ++row)
        for (int i = 0; i < 5 && rows[row][i] != nullptr; ++i)
        {
            OFX_CHECK (knobs.count (rows[row][i]) == 1 && knobs[rows[row][i]].getY() == 26 + 45 * row);
            if (i > 0)
                OFX_CHECK (knobs[rows[row][i]].getX() == knobs[rows[row][i - 1]].getRight());
        }
    OFX_CHECK (std::abs (knobs["Drive"].getX() + knobs["Mix"].getRight() - box.getWidth()) <= 1);

    auto &slower = box.getSpeedArrow (false), &faster = box.getSpeedArrow (true);
    const auto is = [&] (const char* name, float stored, bool left, bool right)
    {
        OFX_CHECK (box.getSpeedName() == name && rig.proc.getPedal (0).k[0] == stored);
        OFX_CHECK (slower.isEnabled() == left && faster.isEnabled() == right);
    };
    const auto click = [] (juce::Button& b) // press and release of the left button in its middle
    {
        const auto at = b.getLocalBounds().getCentre().toFloat();
        const auto now = juce::Time::getCurrentTime();
        const juce::MouseEvent e (juce::Desktop::getInstance().getMainMouseSource(), at,
                                  juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier), 0.5f, 0.0f, 0.0f, 0.0f, 0.0f,
                                  &b, &b, now, at, now, 1, false);
        static_cast<juce::Component&> (b).mouseDown (e);
        static_cast<juce::Component&> (b).mouseUp (e);
    };
    is ("Slow", 0.5f, true, true); // the default
    click (slower);
    is ("Brake", 0.0f, false, true);
    click (slower);
    is ("Brake", 0.0f, false, true);
    click (faster);
    is ("Slow", 0.5f, true, true);
    click (faster);
    is ("Fast", 1.0f, true, false);
    click (faster);
    is ("Fast", 1.0f, true, false);
    rig.proc.setKnob (0, 0, 0.0f); // automation
    editor.refresh();
    is ("Brake", 0.0f, false, true);
    OFX_CHECK (slower.getTooltip().isNotEmpty() && faster.getTooltip().isNotEmpty());
}

OFX_TEST (version_and_rotary_pictures)
{
    const auto dir = juce::SystemStats::getEnvironmentVariable ("OFX_SNAPSHOT_DIR", {});
    Rig rig;
    OFX_CHECK (rig.proc.insertPedal (0, SustainFuzz) && rig.proc.insertPedal (1, TransistorFuzz)
               && rig.proc.insertPedal (2, Rotary) && rig.proc.insertPedal (3, Rotary) && rig.proc.insertPedal (4, Rotary));
    rig.proc.setKnob (2, 0, 0.0f);
    rig.proc.setKnob (4, 0, 1.0f);
    std::unique_ptr<juce::AudioProcessorEditor> base (rig.proc.createEditor());
    auto& editor = dynamic_cast<RigChainEditor&> (*base);
    for (const bool italian : { false, true })
    {
        ofx::core::Translations::get().setLanguage (italian ? ofx::Language::Italian : ofx::Language::English, false);
        ofx::core::Translations::get().dispatchPendingMessages();
        for (int percent : { 100, 75 })
        {
            editor.setSize (1120 * percent / 100, 720 * percent / 100);
            editor.refresh();
            const auto image = editor.createComponentSnapshot (editor.getLocalBounds(), true, 1.0f);
            OFX_CHECK (image.getWidth() == 1120 * percent / 100);
            if (dir.isEmpty())
                continue;
            const auto file = juce::File (dir).getChildFile (juce::String ("rig_rotary_") + (italian ? "it_" : "en_") + juce::String (percent) + ".png");
            file.deleteFile();
            juce::FileOutputStream stream (file);
            if (stream.openedOk())
                juce::PNGImageFormat().writeImageToStream (image, stream);
        }
    }
    ofx::core::Translations::get().setLanguage (ofx::Language::English, false);
    ofx::core::Translations::get().dispatchPendingMessages();
}

// ---------------------------------------------------------------- the wider window
namespace
{
/** 16 places of each section filled: a Rotary, a graphic EQ (two places each) and single pedals. */
void fillSections (Rig& rig)
{
    for (int section = 0; section < 2; ++section)
    {
        rig.proc.setPlaces (section, 16);
        const int types[13] = { Compressor, Overdrive, Rotary, Distortion, GuitarEq, Chorus, Flanger, Phaser, Tremolo, Delay, Reverb, Wah,
                                SustainFuzz };
        for (int i = 0; i < 13; ++i)
            OFX_CHECK (rig.proc.insertPedal (section * kPlaces + i, types[i]));
    }
}

/** Where a component is in the editor's own coordinates. */
juce::Rectangle<int> inEditor (RigChainEditor& editor, juce::Component& c) { return editor.getLocalArea (&c, c.getLocalBounds()); }

/** How many boxes of the first section are fully in view. */
int boxesInView (RigChainEditor& editor)
{
    auto& view = editor.getViewport (0);
    int count = 0;
    for (int i = 0; i < kPlaces; ++i)
        if (auto& box = editor.getBox (i); box.isVisible() && view.getViewArea().contains (box.getBounds()))
            ++count;
    return count;
}

/** Every component that shows lies inside the editor (the strips of the sections scroll: not looked into). */
void checkInside (RigChainEditor& editor, juce::Component& parent)
{
    for (auto* c : parent.getChildren())
    {
        if (! c->isVisible() || dynamic_cast<juce::Viewport*> (&parent) != nullptr)
            continue;
        const auto area = inEditor (editor, *c);
        OFX_CHECK (editor.getLocalBounds().expanded (1).contains (area));
    }
}
} // namespace

OFX_TEST (wider_window_shows_more_places)
{
    Rig rig;
    fillSections (rig);
    std::unique_ptr<juce::AudioProcessorEditor> base (rig.proc.createEditor());
    auto& editor = dynamic_cast<RigChainEditor&> (*base);
    auto& view = editor.getViewport (0);
    const auto size = [&] (int w, int h)
    {
        editor.setSize (w, h);
        editor.refresh();
    };
    OFX_CHECK (editor.getWidth() == 1120 && editor.getHeight() == 720);
    OFX_CHECK (view.getBounds() == juce::Rectangle<int> (18, 70, 952, 206));
    OFX_CHECK (inEditor (editor, view) == juce::Rectangle<int> (18, 70, 952, 206));
    OFX_CHECK (view.getHorizontalScrollBar().isVisible() && boxesInView (editor) == 6); // eight places: two pedals take two
    auto* limits = editor.getConstrainer();
    OFX_CHECK (limits != nullptr && limits->getFixedAspectRatio() == 0.0 && limits->getMinimumWidth() == 840
               && limits->getMinimumHeight() == 540 && limits->getMaximumWidth() == 4160 && limits->getMaximumHeight() == 1440);

    view.setViewPosition (view.getViewedComponent()->getWidth(), 0);
    OFX_CHECK (view.getViewPositionX() > 0);
    size (2080, 720);
    OFX_CHECK (view.getWidth() == 1912 && view.getViewPositionX() == 0 && ! view.getHorizontalScrollBar().isVisible());
    OFX_CHECK (boxesInView (editor) == 13 && inEditor (editor, view).getHeight() == 206); // the same scale

    size (1600, 720);
    OFX_CHECK (view.getWidth() == 1432 && inEditor (editor, view) == juce::Rectangle<int> (18, 70, 1432, 206));
    OFX_CHECK (view.getHorizontalScrollBar().isVisible() && boxesInView (editor) == 9); // twelve places
    editor.reveal (13);
    OFX_CHECK (view.getViewArea().contains (editor.getBox (13).getBounds()));
    editor.reveal (0);
    OFX_CHECK (view.getViewPositionX() == 0 && view.autoScroll (view.getWidth() - 5, 100, 40, 14) && view.getViewPositionX() > 0);

    size (1560, 540); // three quarters: all 16
    OFX_CHECK (view.getWidth() == 1912 && boxesInView (editor) == 13 && std::abs (inEditor (editor, view).getWidth() - 1434) <= 1);

    size (1680, 1080); // the same proportions scale everything
    OFX_CHECK (view.getWidth() == 952 && inEditor (editor, view) == juce::Rectangle<int> (27, 105, 1428, 309));

    for (auto [w, h] : { std::pair { 840, 540 }, std::pair { 840, 1440 }, std::pair { 4160, 540 }, std::pair { 4160, 1440 },
                         std::pair { 2079, 719 }, std::pair { 1601, 901 } })
    {
        size (w, h);
        auto* content = view.getParentComponent();
        checkInside (editor, *content);
        OFX_CHECK (content->getWidth() >= 1120 && content->getWidth() <= 2080);
        // the sections do not run into the cabinet and the meters
        for (auto* c : content->getChildren())
            if (dynamic_cast<juce::Viewport*> (c) != nullptr)
                OFX_CHECK (c->getRight() <= content->getWidth() - 150);
    }
}

OFX_TEST (window_size_is_part_of_the_session)
{
    Rig rig;
    juce::MemoryBlock untouched, resized;
    {
        std::unique_ptr<juce::AudioProcessorEditor> editor (rig.proc.createEditor());
        OFX_CHECK (editor->getWidth() == 1120 && editor->getHeight() == 720);
        OFX_CHECK (! rig.proc.getState().state.hasProperty (ids::editorWidth)); // opening writes nothing
        rig.proc.getStateInformation (untouched);
        rig.proc.getPresets().loadPreset (1);
        const auto preset = rig.proc.getPresets().getCurrentName();
        editor->setSize (1600, 800);
        OFX_CHECK (rig.proc.getPresets().getCurrentName() == preset);
        rig.proc.getPresets().loadPreset (0); // presets leave the window alone
        OFX_CHECK (editor->getWidth() == 1600 && (int) rig.proc.getState().state.getProperty (ids::editorWidth) == 1600);
        rig.proc.getStateInformation (resized);
        rig.proc.setStateInformation (untouched.getData(), (int) untouched.getSize());
        OFX_CHECK (editor->getWidth() == 1600 && editor->getHeight() == 800); // an open window stays as it is
    }
    Rig other;
    other.proc.setStateInformation (resized.getData(), (int) resized.getSize());
    const auto opened = [&other]
    {
        std::unique_ptr<juce::AudioProcessorEditor> editor (other.proc.createEditor());
        return std::pair { editor->getWidth(), editor->getHeight() };
    };
    OFX_CHECK (opened() == (std::pair { 1600, 800 }));
    other.proc.getState().state.setProperty (ids::editorWidth, "wide", nullptr);
    OFX_CHECK (opened() == (std::pair { 1120, 720 }));
    other.proc.getState().state.setProperty (ids::editorWidth, 100000, nullptr);
    other.proc.getState().state.setProperty (ids::editorHeight, 10, nullptr);
    OFX_CHECK (opened() == (std::pair { 4160, 540 }));
}

OFX_TEST (wide_window_pictures)
{
    const auto dir = juce::SystemStats::getEnvironmentVariable ("OFX_SNAPSHOT_DIR", {});
    Rig rig;
    fillSections (rig);
    std::unique_ptr<juce::AudioProcessorEditor> base (rig.proc.createEditor());
    auto& editor = dynamic_cast<RigChainEditor&> (*base);
    const struct
    {
        int w, h;
        bool italian;
    } shots[] = { { 2080, 720, true }, { 1560, 540, true }, { 1600, 720, true }, { 1120, 720, false } };
    for (const auto& shot : shots)
    {
        ofx::core::Translations::get().setLanguage (shot.italian ? ofx::Language::Italian : ofx::Language::English, false);
        ofx::core::Translations::get().dispatchPendingMessages();
        editor.setSize (shot.w, shot.h);
        editor.refresh();
        const auto image = editor.createComponentSnapshot (editor.getLocalBounds(), true, 1.0f);
        OFX_CHECK (image.getWidth() == shot.w && image.getHeight() == shot.h);
        if (dir.isEmpty())
            continue;
        const auto file = juce::File (dir).getChildFile ("rig_wide_" + juce::String (shot.w) + "x" + juce::String (shot.h)
                                                         + (shot.italian ? "_it.png" : "_en.png"));
        file.deleteFile();
        juce::FileOutputStream stream (file);
        if (stream.openedOk())
            juce::PNGImageFormat().writeImageToStream (image, stream);
    }
    ofx::core::Translations::get().setLanguage (ofx::Language::English, false);
    ofx::core::Translations::get().dispatchPendingMessages();
}

/** The two-place delays and the menu buttons of the time pedals; with OFX_SNAPSHOT_DIR, pictures of them. */
OFX_TEST (editor_time_pedals)
{
    Rig rig;
    rig.proc.setPlaces (0, 9);
    insert (rig, 0, Delay);
    insert (rig, 1, Reverb);
    insert (rig, 2, MultibandDelay);
    insert (rig, 3, MultiDelay);
    settle (rig);
    std::unique_ptr<juce::AudioProcessorEditor> base (rig.proc.createEditor());
    auto& editor = dynamic_cast<RigChainEditor&> (*base);
    editor.setSize (1120, 720);
    editor.refresh();
    OFX_CHECK (editor.getBox (0).getWidth() == 232 && editor.getBox (1).getWidth() == 112
               && editor.getBox (2).getWidth() == 232 && editor.getBox (3).getWidth() == 112);

    // entries of the menus, by their position in the list
    editor.getBox (0).choose (5, 2);  // Ping-pong
    editor.getBox (0).choose (7, 4);  // Analog BBD
    editor.getBox (1).choose (0, 14); // Non-linear
    OFX_CHECK_NEAR (rig.get ("pre1.k6"), 0.2, 1.0e-5);
    OFX_CHECK_NEAR (rig.get ("pre1.k8"), 0.75, 1.0e-5);
    OFX_CHECK_NEAR (rig.get ("pre2.k1"), 13.0 / 14.0, 1.0e-5);
    editor.getBox (1).choose (0, 4);
    // the switches are buttons
    auto click = [&editor] (int box, const juce::String& text)
    {
        for (auto* child : editor.getBox (box).getChildren())
            if (auto* b = dynamic_cast<juce::TextButton*> (child); b != nullptr && b->isVisible() && b->getButtonText() == text)
            {
                b->onClick();
                return true;
            }
        return false;
    };
    OFX_CHECK (click (0, "Reverse") && rig.get ("pre1.k9") == 1.0f);
    OFX_CHECK (click (0, "Modulation") && rig.get ("pre1.k10") == 1.0f);
    OFX_CHECK (click (0, "Mono") && rig.get ("pre1.k22") == 1.0f);
    OFX_CHECK (click (2, "Ping-pong") && rig.get ("pre3.k15") == 1.0f);
    OFX_CHECK (click (3, "Ping-pong") && rig.get ("pre4.k8") == 1.0f);

    juce::MemoryBlock state;
    rig.proc.getStateInformation (state);
    Rig again;
    again.proc.setStateInformation (state.getData(), (int) state.getSize());
    OFX_CHECK (again.proc.getPedal (2).type == MultibandDelay && again.proc.getPedal (2).k[14] == 1.0f
               && again.proc.getPedal (0).k[9] == 1.0f);

    const auto dir = juce::SystemStats::getEnvironmentVariable ("OFX_SNAPSHOT_DIR", {});
    auto save = [&] (const juce::String& name)
    {
        editor.refresh();
        const auto image = editor.createComponentSnapshot (editor.getLocalArea (&editor.getViewport (0), editor.getViewport (0).getLocalBounds()), true, 2.0f);
        if (dir.isEmpty())
            return;
        const auto file = juce::File (dir).getChildFile (name);
        file.deleteFile();
        juce::FileOutputStream stream (file);
        if (stream.openedOk())
            juce::PNGImageFormat().writeImageToStream (image, stream);
    };
    for (const bool italian : { false, true })
    {
        ofx::core::Translations::get().setLanguage (italian ? ofx::Language::Italian : ofx::Language::English, false);
        ofx::core::Translations::get().dispatchPendingMessages();
        const juce::String suffix = italian ? "_it.png" : ".png";
        // the longest names on the buttons
        editor.getBox (0).choose (5, 4);
        editor.getBox (0).choose (7, 3);
        editor.getBox (1).choose (0, 9);
        editor.getBox (2).choose (13, 2); // the longest names of the narrow buttons
        editor.getBox (3).choose (6, 2);
        editor.getBox (2).choose (10, 4); // 1/4D, 1/8T
        editor.getBox (2).choose (11, 7);
        save ("rig_pedals" + suffix);
        editor.getBox (0).choose (5, 1);
        editor.getBox (0).choose (7, 4);
        editor.getBox (1).choose (0, 3);
        editor.getBox (2).choose (13, 3);
        editor.getBox (3).choose (6, 3);
        save ("rig_multiband" + suffix);
    }
    ofx::core::Translations::get().setLanguage (ofx::Language::English, false);
    ofx::core::Translations::get().dispatchPendingMessages();
}

/** The factory presets put the delay on Ping-pong and the reverb on Hall. */
OFX_TEST (factory_presets_time_pedals)
{
    Rig rig;
    bool pingPong = false, hall = false;
    for (int p = 0; p < 40; ++p)
    {
        rig.proc.getPresets().loadPreset (p);
        for (int i = 0; i < 2 * kPlaces; ++i)
        {
            const auto d = rig.proc.getPedal (i);
            pingPong = pingPong || (d.type == Delay && stepIndex (pedalInfo (Delay).knobs[5], d.k[5]) == 1);
            hall = hall || (d.type == Reverb && stepIndex (pedalInfo (Reverb).knobs[0], d.k[0]) == 6);
        }
    }
    OFX_CHECK (pingPong && hall);
}

// ---------------------------------------------------------------- the drum's record head and heads view
OFX_TEST (delay_heads_view_opens_edits_and_closes)
{
    auto& translations = ofx::core::Translations::get();
    for (const bool italian : { false, true })
    {
        translations.setLanguage (italian ? ofx::Language::Italian : ofx::Language::English, false);
        Rig rig;
        insert (rig, 0, Delay);
        settle (rig);
        std::unique_ptr<juce::AudioProcessorEditor> base (rig.proc.createEditor());
        auto& editor = dynamic_cast<RigChainEditor&> (*base);
        editor.refresh();
        translations.dispatchPendingMessages();
        auto& box = editor.getBox (0);
        auto button = [&box] (const juce::String& text) -> juce::TextButton*
        {
            for (auto* child : box.getChildren())
                if (auto* b = dynamic_cast<juce::TextButton*> (child); b != nullptr && b->isVisible() && b->getButtonText() == text)
                    return b;
            return nullptr;
        };
        const juce::String heads = italian ? "Testine" : "Heads", character = italian ? "Digitale" : "Digital",
                           longHead = italian ? "Lunga" : "Long", shortHead = italian ? "Corta" : "Short";
        const juce::String reverse = italian ? "Inverso" : "Reverse";
        const auto plain = shownKnobs (box);
        OFX_CHECK (plain.size() == 6 && button (heads) == nullptr && button (character) != nullptr);
        OFX_CHECK (button (reverse) != nullptr && button ("Ping-pong") == nullptr);

        box.choose (5, 3); // Tape Echo
        editor.refresh();
        OFX_CHECK (button (heads) != nullptr && button (character) != nullptr && button ("Ping-pong") == nullptr);
        OFX_CHECK (button (reverse) != nullptr && ! button (reverse)->isEnabled());
        if (const auto dir = juce::SystemStats::getEnvironmentVariable ("OFX_SNAPSHOT_DIR", {}); dir.isNotEmpty())
            for (bool open : { false, true })
            {
                button (heads)->setToggleState (open, juce::sendNotificationSync);
                editor.refresh();
                const auto file = juce::File (dir).getChildFile (juce::String (open ? "rig_tape_heads" : "rig_tape") + (italian ? "_it.png" : "_en.png"));
                file.deleteFile();
                juce::FileOutputStream stream (file);
                juce::PNGImageFormat().writeImageToStream (box.createComponentSnapshot (box.getLocalBounds(), true, 3.0f), stream);
            }

        box.choose (5, 4); // Drum Echo
        editor.refresh();
        OFX_CHECK (button (heads) != nullptr && button (character) == nullptr && button (shortHead) != nullptr);
        OFX_CHECK (shownKnobs (box).size() == 6);
        box.choose (DelayPedal::kRecordKnob, 2);
        editor.refresh();
        OFX_CHECK (button (longHead) != nullptr && rig.get ("pre1.k13") == 1.0f);

        button (heads)->setToggleState (true, juce::sendNotificationSync);
        editor.refresh();
        const auto open = shownKnobs (box);
        OFX_CHECK (open.size() == 12 && button (longHead) == nullptr && button (italian ? "Modulazione" : "Modulation") == nullptr);
        for (const auto& a : open)
        {
            OFX_CHECK (box.getLocalBounds().contains (a.second));
            for (const auto& b : open)
                OFX_CHECK (a.first == b.first || ! a.second.intersects (b.second));
        }
        OFX_CHECK (editor.createComponentSnapshot (editor.getLocalBounds()).isValid());
        for (auto* child : box.getChildren())
            if (auto* knob = dynamic_cast<PedalKnob*> (child); knob != nullptr && knob->isVisible())
            {
                const auto caption = knob->getCaption();
                const bool volume = caption.startsWith ("Volume "), pan = caption.startsWith ("Pan ");
                if (! volume && ! pan)
                    continue;
                const int index = (volume ? DelayPedal::kVolumeKnob : DelayPedal::kPanKnob) + caption.getTrailingIntValue() - 1;
                dynamic_cast<juce::Slider&> (*knob->getChildComponent (0)).setValue (0.25, juce::sendNotificationSync);
                const auto id = "pre1.k" + juce::String (index + 1);
                OFX_CHECK_NEAR (rig.get (id.toRawUTF8()), 0.25, 1.0e-5);
                // left double click: a pan goes to the centre, a volume to its default
                auto& dial = *knob->getChildComponent (0);
                const auto at = dial.getLocalBounds().getCentre().toFloat();
                const auto now = juce::Time::getCurrentTime();
                dial.mouseDoubleClick ({ juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier),
                                         0.5f, 0.0f, 0.0f, 0.0f, 0.0f, &dial, &dial, now, at, now, 2, false });
                OFX_CHECK_NEAR (rig.get (id.toRawUTF8()), pan ? 0.5 : (double) pedalInfo (Delay).knobs[index].def, 1.0e-5);
            }

        button (heads)->setToggleState (false, juce::sendNotificationSync);
        editor.refresh();
        OFX_CHECK (shownKnobs (box).size() == 6 && button (longHead) != nullptr);

        button (heads)->setToggleState (true, juce::sendNotificationSync);
        box.choose (5, 1); // a new mode closes it
        editor.refresh();
        OFX_CHECK (button (heads) == nullptr && button (character) != nullptr && shownKnobs (box).size() == 6);
        box.choose (5, 4);
        editor.refresh();
        OFX_CHECK (button (heads) != nullptr && ! button (heads)->getToggleState() && shownKnobs (box).size() == 6);
    }
    translations.setLanguage (ofx::Language::English, false);
    translations.dispatchPendingMessages();
}
