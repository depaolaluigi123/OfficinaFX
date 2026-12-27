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
                              { GrainDelay, Harmonizer, NoiseReducer, MultiComp, ReverseDelay, ReverseVerb, BassDrive, Doubler } };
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

// ---------------------------------------------------------------- version 1 states
namespace
{
/** A state as version 1 wrote it: without the version and without the parameters added since. */
juce::MemoryBlock asVersion1 (RigChainProcessor& proc)
{
    juce::MemoryBlock now, old;
    proc.getStateInformation (now);
    auto xml = juce::AudioProcessor::getXmlFromBinary (now.getData(), (int) now.getSize());
    xml->removeAttribute ("rig_version");
    for (int i = xml->getNumChildElements(); --i >= 0;)
    {
        auto* child = xml->getChildElement (i);
        const auto id = child->getStringAttribute ("id");
        bool newer = id == "ampEqOn";
        if (id.containsChar ('.'))
        {
            const int place = id.upToFirstOccurrenceOf (".", false, false).retainCharacters ("0123456789").getIntValue();
            const auto what = id.fromFirstOccurrenceOf (".", false, false);
            newer = place > 8 || (what.startsWithChar ('k') && what.substring (1).getIntValue() > 6);
        }
        if (newer)
            xml->removeChildElement (child, true);
    }
    juce::AudioProcessor::copyXmlToBinary (*xml, old);
    return old;
}

/** The guitar synth of version 1, kept as the reference of what a migrated one must sound like. */
struct VersionOneSynth
{
    static double blep (double t, double dt)
    {
        if (t < dt)
        {
            t /= dt;
            return t + t - t * t - 1.0;
        }
        if (t > 1.0 - dt)
        {
            t = (t - 1.0) / dt;
            return t * t + t + t + 1.0;
        }
        return 0.0;
    }

    static Signal render (const Signal& input, const float* k)
    {
        const double fs = ofxtest::sampleRate();
        ofx::dsp::PitchDetector detector;
        ofx::dsp::PitchDetector::Config config;
        config.minHz = 40.0;
        config.periodsInWindow = 2.2;
        detector.prepare (fs, config);
        Follower env;
        env.set (fs, 0.005, 0.080);
        ofx::dsp::SvfFilter filter;
        filter.prepare (fs);
        Knob glide;
        glide.prepare (fs, 8.0);
        const double cutoff = 100.0 * std::pow (50.0, (double) k[3]), sens = k[4], m = k[5];
        double hz = 0.0, phase[3] = {};
        int counter = 0;
        Signal out (input.size());
        for (size_t i = 0; i < input.size(); ++i)
        {
            const double in = input[i];
            if (detector.push (in) && detector.get().voiced && detector.get().hz > 0.0)
            {
                if (hz <= 0.0)
                    glide.reset();
                hz = detector.get().hz;
            }
            const double e = env.next (std::abs (in));
            glide.set (hz);
            const double f = glide.next();
            static constexpr double ratio[3] = { 0.5, 2.0, 1.0 };
            double osc[3] = {};
            if (hz > 0.0)
                for (int v = 0; v < 3; ++v)
                {
                    const double dt = std::min (0.45, f * ratio[v] / fs);
                    phase[v] += dt;
                    phase[v] -= std::floor (phase[v]);
                    osc[v] = (phase[v] < 0.5 ? 1.0 : -1.0) + blep (phase[v], dt) - blep (std::fmod (phase[v] + 0.5, 1.0), dt);
                }
            if (counter == 0)
            {
                const double x = juce::jlimit (0.0, 1.0, (levelDb (e) + 40.0) / 30.0);
                filter.set (ofx::dsp::SvfFilter::Mode::LowPass, std::min (cutoff * std::pow (2.0, 3.0 * sens * x), 0.4 * fs), 2.0);
            }
            counter = (counter + 1) & 7;
            const double s = k[0], o = k[1], q = k[2];
            const double voice = filter.process ((s * osc[0] + o * osc[1] + q * osc[2]) * e / (1.0 + 0.5 * (s + o + q))) * 1.5;
            out[i] = (float) (std::min (1.0, 2.0 - 2.0 * m) * in + std::min (1.0, 2.0 * m) * voice);
        }
        return out;
    }
};

double componentOf (const Signal& s, double hz)
{
    double re = 0.0, im = 0.0, norm = 0.0;
    const int from = ofxtest::samples (0.5), n = (int) s.size() - from;
    for (int i = 0; i < n; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos (2.0 * ofxtest::kTestPi * i / n), a = 2.0 * ofxtest::kTestPi * hz * i / ofxtest::sampleRate();
        re += w * s[(size_t) (from + i)] * std::cos (a);
        im += w * s[(size_t) (from + i)] * std::sin (a);
        norm += w;
    }
    return 2.0 * std::sqrt (re * re + im * im) / norm;
}
} // namespace

OFX_TEST (version_1_states_keep_their_settings)
{
    // the old choices of the delay's Sync and what they mean now: {host tempo, division}
    const int host[8] = { 0, 1, 1, 1, 1, 1, 1, 1 }, division[8] = { 12, 15, 12, 13, 9, 10, 11, 6 };
    const double oldBeats[8] = { 0.0, 2.0, 1.0, 1.5, 0.5, 0.75, 1.0 / 3.0, 0.25 };
    for (int sync = 0; sync < 8; ++sync)
    {
        Rig before;
        insert (before, 0, Delay);
        insert (before, 1, Octaver);
        insert (before, kPlaces + 7, Reverb);
        before.set ("pre1.k1", 0.4f);
        before.set ("pre1.k2", (float) sync / 7.0f);
        before.set ("pre2.k4", 0.5f); // unused by version 1
        if (sync == 3)
            before.set ("ampTreble", 7.0f);
        const auto state = asVersion1 (before.proc);

        Rig rig;
        rig.set ("ampEqOn", 1.0f);
        insert (rig, 12, Fuzz); // must not survive the load
        rig.proc.setPlaces (0, 16);
        rig.proc.setStateInformation (state.getData(), (int) state.getSize());
        const auto delay = rig.proc.getPedal (0), octaver = rig.proc.getPedal (1);
        OFX_CHECK (delay.type == Delay && octaver.type == Octaver && rig.proc.getPedal (kPlaces + 7).type == Reverb);
        OFX_CHECK (stepIndex (pedalInfo (Delay).knobs[1], delay.k[1]) == host[sync]);
        OFX_CHECK (stepIndex (pedalInfo (Delay).knobs[6], delay.k[6]) == division[sync]);
        ofx::dsp::HostTempo tempo;
        tempo.bpm = 97.0;
        const double wanted = sync == 0 ? 0.001 * knobValue (pedalInfo (Delay).knobs[0], 0.4f) : oldBeats[sync] * 60.0 / 97.0;
        OFX_CHECK_NEAR (DelayPedal::delaySeconds (delay.k.data(), tempo), wanted, 1.0e-6);
        OFX_CHECK (octaver.k[3] == 0.0f && std::abs (octaver.k[1] - 0.25f) < 1.0e-6f);
        OFX_CHECK (octaver.k[4] == 0.0f && octaver.k[5] == 0.0f);
        OFX_CHECK (rig.get ("ampEqOn") == (sync == 3 ? 1.0f : 0.0f));
        OFX_CHECK (rig.proc.getPlaces (0) == 8 && rig.proc.getPlaces (1) == 8 && rig.proc.getPedal (12).type == Empty);
        // saved again it is a version 2 state: loading it changes nothing
        rig.set ("pre2.k4", 0.75f);
        juce::MemoryBlock again;
        rig.proc.getStateInformation (again);
        Rig third;
        third.proc.setStateInformation (again.getData(), (int) again.getSize());
        OFX_CHECK_NEAR (third.proc.getPedal (1).k[3], 0.75, 1.0e-6);
    }
}

OFX_TEST (octaver_states_without_mode_and_second_octave_load_as_mono_without_it)
{
    for (bool removed : { false, true })
    {
        Rig before;
        insert (before, 0, Octaver);
        before.set ("pre1.k5", 0.5f); // what both held while the pedal did not have them
        before.set ("pre1.k6", 0.5f);
        juce::MemoryBlock state;
        before.proc.getStateInformation (state);
        if (removed)
        {
            auto xml = juce::AudioProcessor::getXmlFromBinary (state.getData(), (int) state.getSize());
            for (int i = xml->getNumChildElements(); --i >= 0;)
                if (const auto id = xml->getChildElement (i)->getStringAttribute ("id"); id == "pre1.k5" || id == "pre1.k6")
                    xml->removeChildElement (xml->getChildElement (i), true);
            state.reset();
            juce::AudioProcessor::copyXmlToBinary (*xml, state);
        }
        Rig rig;
        rig.proc.setStateInformation (state.getData(), (int) state.getSize());
        const auto octaver = rig.proc.getPedal (0);
        OFX_CHECK (octaver.type == Octaver && octaver.k[4] == 0.0f && octaver.k[5] == 0.0f);
    }
}

OFX_TEST (version_1_guitar_synth_sounds_the_same)
{
    const float settings[3][6] = { { 0.5f, 0.3f, 0.5f, 0.6f, 0.5f, 0.5f }, { 1.0f, 0.8f, 1.0f, 0.9f, 1.0f, 1.0f },
                                   { 0.0f, 0.0f, 1.0f, 0.2f, 0.0f, 1.0f } };
    for (const auto& k : settings)
    {
        Rig before;
        insert (before, 0, GuitarSynth);
        before.set ("ampOn", 0.0f);
        for (int i = 0; i < 6; ++i)
            before.set (ids::knob (0, i).toRawUTF8(), k[i]);
        const auto state = asVersion1 (before.proc);
        Rig rig;
        rig.proc.setStateInformation (state.getData(), (int) state.getSize());
        settle (rig);
        const auto in = ofxtest::sine (ofxtest::samples (1.5), 220.0, -20.0);
        const auto now = rig.run (in).l;
        auto voice = now, then = VersionOneSynth::render (in, k);
        // the dry signal is taken out: how it adds to the voice depends on when the oscillators started
        const float dry = std::min (1.0f, 2.0f - 2.0f * k[5]);
        for (size_t i = 0; i < in.size(); ++i)
        {
            voice[i] -= dry * in[i];
            then[i] -= dry * in[i];
        }
        double worst = 0.0, loudest = 0.0;
        for (double hz : { 110.0, 220.0, 330.0, 440.0, 660.0, 880.0, 1320.0, 2200.0 })
            loudest = std::max (loudest, componentOf (then, hz));
        for (double hz : { 110.0, 220.0, 330.0, 440.0, 660.0, 880.0, 1320.0, 2200.0 })
            if (const double a = componentOf (then, hz); a > 0.02 * loudest)
                worst = std::max (worst, std::abs (ofxtest::toDb (componentOf (voice, hz) / a)));
        std::printf ("    migrated synth against the old one: components within %.2f dB\n", worst);
        OFX_CHECK (worst < 0.6);
    }
}

OFX_TEST (version_1_wah_and_phaser_keep_their_voice_and_stages)
{
    for (int old = 0; old < 3; ++old)
    {
        Rig before;
        insert (before, 0, Wah);
        insert (before, 1, Phaser);
        before.set ("pre1.k5", 0.5f); // unused by version 1
        before.set ("pre2.k4", (float) old / 2.0f); // 4 | 6 | 8
        const auto state = asVersion1 (before.proc);
        Rig rig;
        rig.proc.setStateInformation (state.getData(), (int) state.getSize());
        OFX_CHECK (rig.proc.getPedal (0).k[4] == 0.0f);
        OFX_CHECK (stepIndex (pedalInfo (Phaser).knobs[3], rig.proc.getPedal (1).k[3]) == old + 1);
    }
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
    editor.choosePlaces (1, 8);
    OFX_CHECK (rig.proc.getPlaces (1) == 8); // 8 pedals fit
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
