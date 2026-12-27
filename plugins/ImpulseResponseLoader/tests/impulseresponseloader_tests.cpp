// Tests of Officina Impulse Response Loader (see plugins/ImpulseResponseLoader/SPEC.md); run at 44.1 and 96 kHz by CTest.
#include <ofx/test/ProcessorTests.h>

#include <ImpulseResponseLoaderIds.h>
#include <ImpulseResponseLoaderProcessor.h>

#include <juce_audio_formats/juce_audio_formats.h>

#include <chrono>
#include <cmath>

using namespace ofx::impulseresponseloader;
using ofxtest::Signal;
using ofxtest::samples;
using ofxtest::sampleRate;

namespace
{
using Plugin = ImpulseResponseLoaderProcessor;
using Rig = ofxtest::Rig<Plugin>;

/** Fully wet, no normalisation: the output is the plain convolution of the input with the IR. */
void wetOnly (Rig& rig)
{
    rig.set (ids::mix, 100.0f);
    rig.set (ids::normalize, 0.0f);
}

void useIr (Rig& rig, const std::vector<float>& ir, int slot = 0)
{
    rig.proc.setImpulseResponseBuffer (slot, { ir }, sampleRate());
    OFX_CHECK (rig.proc.waitUntilIdle());
}

std::vector<float> noiseVec (int n, unsigned seed, float amp)
{
    return ofxtest::noise (n, amp, seed);
}
} // namespace

OFX_TEST (identity_impulse_is_a_null)
{
    Rig rig;
    wetOnly (rig);
    useIr (rig, { 1.0f });
    const auto in = noiseVec (samples (0.5), 7, 0.5f);
    const auto out = rig.run (in, 333);
    OFX_CHECK (ofxtest::nullDb (in, out.l) < -120.0);
    OFX_CHECK (ofxtest::nullDb (in, out.r) < -120.0);
}

OFX_TEST (two_tap_ir_gives_an_exact_echo)
{
    for (int delay : { 50, 700, 3000, 20000, 90000 })
    {
        Rig rig;
        wetOnly (rig);
        std::vector<float> ir ((size_t) delay + 1, 0.0f);
        ir[0] = 1.0f;
        ir[(size_t) delay] = 0.5f;
        useIr (rig, ir);
        const auto out = rig.run (ofxtest::impulse (delay + 4000, 10, 1.0f), 480);
        OFX_CHECK (std::abs (out.l[10] - 1.0f) < 1.0e-5f);
        OFX_CHECK (std::abs (out.l[(size_t) (10 + delay)] - 0.5f) < 1.0e-5f);
        double stray = 0.0;
        for (size_t i = 0; i < out.l.size(); ++i)
            if ((int) i != 10 && (int) i != 10 + delay)
                stray = std::max (stray, (double) std::abs (out.l[i]));
        OFX_CHECK (stray < 1.0e-5);
    }
}

OFX_TEST (matches_direct_convolution_for_any_block_size)
{
    const int irLen = 30000, n = 9000;
    const auto ir = noiseVec (irLen, 3, 0.1f);
    const auto in = noiseVec (n, 4, 0.5f);
    std::vector<double> ref ((size_t) n, 0.0);
    for (int i = 0; i < n; ++i)
        for (int k = 0; k <= i && k < irLen; ++k)
            ref[(size_t) i] += (double) in[(size_t) (i - k)] * (double) ir[(size_t) k];
    for (auto blocks : { std::vector<int> { 480 }, std::vector<int> { 1, 7, 64, 129, 1000, 3 } })
    {
        Rig rig;
        wetOnly (rig);
        useIr (rig, ir);
        const auto out = rig.run (in, in, nullptr, nullptr, blocks);
        double err = 0.0, sig = 0.0;
        for (int i = 0; i < n; ++i)
        {
            err += std::pow ((double) out.l[(size_t) i] - ref[(size_t) i], 2.0);
            sig += ref[(size_t) i] * ref[(size_t) i];
        }
        OFX_CHECK (10.0 * std::log10 (err / sig + 1.0e-30) < -110.0);
    }
}

OFX_TEST (loading_never_blocks_the_audio_thread)
{
    Rig rig;
    rig.set (ids::mix, 50.0f);
    OFX_CHECK (rig.proc.waitUntilIdle());
    rig.proc.setBuildDelayMs (1500);
    rig.set (ids::stretch, 150.0f); // forces a rebuild in the background
    rig.proc.setFileLoader ([] (const juce::File&) { juce::Thread::sleep (800); return SourceIr {}; });
    rig.proc.setSlotFile (1, juce::File ("does-not-matter.wav"));
    double worstMs = 0.0;
    const auto start = std::chrono::steady_clock::now();
    const int blockSize = 480;
    int blocks = 0;
    while (std::chrono::steady_clock::now() - start < std::chrono::milliseconds (900))
    {
        const auto t0 = std::chrono::steady_clock::now();
        rig.run (noiseVec (blockSize, 5, 0.3f), blockSize);
        const auto dt = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count();
        worstMs = std::max (worstMs, dt);
        ++blocks;
        juce::Thread::sleep (2);
    }
    std::printf ("    %d blocks while loading, worst block %.2f ms\n", blocks, worstMs);
    // worstMs proves that no block waited for the loader (800 ms) or the rebuild (1500 ms). The block
    // count only proves that the loop kept running: sleep(2) can last 20 ms on a busy machine (macOS CI
    // runners gave 42 blocks), so the minimum is low on purpose.
    OFX_CHECK (blocks > 10 && worstMs < 200.0);
    rig.proc.setBuildDelayMs (0);
    OFX_CHECK (rig.proc.waitUntilIdle());
}

OFX_TEST (ab_crossfade_half_is_the_average)
{
    const auto in = noiseVec (samples (0.6), 11, 0.4f);
    auto runWith = [&] (float cf)
    {
        Rig rig;
        rig.set (ids::mix, 100.0f);
        rig.set (ids::sourceA, (float) kSourceSmallRoom);
        rig.set (ids::sourceB, (float) kSourcePlate);
        rig.set (ids::crossfadeAB, cf);
        OFX_CHECK (rig.proc.waitUntilIdle());
        return rig.run (in, 480);
    };
    const auto a = runWith (0.0f), b = runWith (100.0f), m = runWith (50.0f);
    Signal avg (a.l.size());
    for (size_t i = 0; i < avg.size(); ++i)
        avg[i] = 0.5f * (a.l[i] + b.l[i]);
    OFX_CHECK (ofxtest::rmsDb (a.l) > -40.0 && ofxtest::nullDb (a.l, b.l) > -3.0);
    OFX_CHECK (ofxtest::nullDb (avg, m.l) < -100.0);
}

OFX_TEST (generated_irs_are_usable)
{
    for (int src = kSourceSmallRoom; src < kNumSources; ++src)
    {
        Rig rig;
        rig.set (ids::sourceA, (float) src);
        rig.set (ids::mix, 100.0f);
        OFX_CHECK (rig.proc.waitUntilIdle());
        const auto info = rig.proc.getSlotInfo (0);
        OFX_CHECK (info.status == kStatusOk && info.seconds > 0.04 && ! info.envelope.empty());
        const auto out = rig.run (ofxtest::concat ({ ofxtest::impulse (samples (0.1), 0), ofxtest::silence (samples (2.0)) }));
        OFX_CHECK (ofxtest::isBounded (out.l, 8.0f) && ofxtest::allFinite (out.r));
        const double e = std::pow (ofxtest::rmsLinear (out.l), 2.0) * (double) out.l.size();
        OFX_CHECK (e > 0.5 && e < 2.0); // normalised to unit energy (stereo IRs: per channel about 0.5..1)
    }
}

OFX_TEST (stretch_and_reverse_change_the_ir)
{
    Rig rig;
    OFX_CHECK (rig.proc.waitUntilIdle());
    rig.set (ids::sourceA, (float) kSourceSmallRoom);
    OFX_CHECK (rig.proc.waitUntilIdle());
    const double base = rig.proc.getSlotInfo (0).seconds;
    rig.set (ids::stretch, 200.0f);
    OFX_CHECK (rig.proc.waitUntilIdle());
    const double longer = rig.proc.getSlotInfo (0).seconds;
    OFX_CHECK (std::abs (longer / base - 2.0) < 0.05);
    rig.set (ids::stretch, 100.0f);
    rig.set (ids::irLength, 50.0f);
    OFX_CHECK (rig.proc.waitUntilIdle());
    OFX_CHECK (std::abs (rig.proc.getSlotInfo (0).seconds / base - 0.5) < 0.05);
}

OFX_TEST (file_state_round_trip_and_missing_files)
{
    const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("ofx_irplayer_test_" + juce::String ((int) ofxtest::sampleRate()));
    dir.createDirectory();
    const auto wav = dir.getChildFile ("ir.wav");
    {
        wav.deleteFile();
        juce::WavAudioFormat fmt;
        std::unique_ptr<juce::FileOutputStream> stream (wav.createOutputStream());
        std::unique_ptr<juce::AudioFormatWriter> w (fmt.createWriterFor (stream.get(), 48000.0, 1, 24, {}, 0));
        OFX_CHECK (w != nullptr);
        if (w == nullptr)
            return;
        stream.release();
        juce::AudioBuffer<float> b (1, 2000);
        b.clear();
        b.setSample (0, 0, 1.0f);
        b.setSample (0, 500, 0.5f);
        w->writeFromAudioSampleBuffer (b, 0, 2000);
    }
    juce::MemoryBlock state;
    {
        Rig rig;
        rig.proc.setSlotFile (0, wav);
        OFX_CHECK (rig.proc.waitUntilIdle());
        OFX_CHECK (rig.proc.getSlotInfo (0).status == kStatusOk);
        rig.proc.getStateInformation (state);
    }
    {
        Rig rig;
        rig.proc.setStateInformation (state.getData(), (int) state.getSize());
        OFX_CHECK (rig.proc.waitUntilIdle());
        OFX_CHECK (rig.proc.getSlotFile (0) == wav);
        OFX_CHECK (rig.proc.getSlotInfo (0).status == kStatusOk);
        OFX_CHECK (rig.proc.getSlotInfo (0).name == "ir.wav");
    }
    wav.deleteFile();
    {
        Rig rig;
        rig.proc.setStateInformation (state.getData(), (int) state.getSize());
        OFX_CHECK (rig.proc.waitUntilIdle());
        OFX_CHECK (rig.proc.getSlotInfo (0).status == kStatusMissing);
        const auto out = rig.run (noiseVec (4800, 2, 0.3f), 480);
        OFX_CHECK (ofxtest::isBounded (out.l) && ofxtest::isBounded (out.r));
    }
    dir.deleteRecursively();
}

OFX_TEST (eq_delay_and_phase_invert)
{
    Rig rig;
    wetOnly (rig);
    useIr (rig, { 1.0f });
    rig.set (ids::phaseInvL, 1.0f);
    rig.set (ids::delayR, 5.0f);
    rig.run (ofxtest::silence (samples (0.5)), 480); // let the delay settle
    const auto out = rig.run (ofxtest::impulse (samples (0.1), 100, 1.0f), 480);
    OFX_CHECK (std::abs (out.l[100] + 1.0f) < 1.0e-4f);
    {
        const size_t c = (size_t) (100 + (int) std::lround (0.005 * sampleRate()));
        float sum = 0.0f;
        for (size_t i = c - 2; i <= c + 2; ++i)
            sum += out.r[i];
        OFX_CHECK (std::abs (sum - 1.0f) < 0.02f); // fractional delay spreads the click over two samples
    }
    rig.set (ids::lowGain, 12.0f);
    OFX_CHECK (ofxtest::isBounded (rig.run (noiseVec (4800, 1, 0.3f), 480).l));
}

OFX_TEST (fuzz) { ofxtest::checkFuzz<Plugin>(); }
OFX_TEST (state_round_trip) { ofxtest::checkStateRoundTrip<Plugin>(); }
OFX_TEST (mono_switch) { ofxtest::checkMonoSwitch<Plugin>(); }
OFX_TEST (bypass) { ofxtest::checkBypass<Plugin>(); }
OFX_TEST (latency_is_zero)
{
    ofxtest::checkLatencyMatchesImpulse<Plugin> ([] (Rig& rig) { rig.set (ids::mix, 0.0f); });
}
OFX_TEST (translations) { ofxtest::checkTranslations<Plugin>(); }
OFX_TEST (parameter_text) { ofxtest::checkParameterText<Plugin>(); }
OFX_TEST (presets_process) { ofxtest::checkPresetsProcess<Plugin>(); }
OFX_TEST (editor_renders) { ofxtest::checkEditorRenders<Plugin>(); }

// These two compare separate runs, so each run first waits for the builder thread: otherwise the
// engine reaches the audio thread after a different number of blocks in each run (seen on a busy
// macOS CI machine) and the outputs differ for that reason alone.
// the host resets on transport stop: the next start must not replay audio from before (clicks)
OFX_TEST (reset_clears_state)
{
    ofxtest::checkResetClearsState<Plugin> ([] (Rig& rig) { OFX_CHECK (rig.proc.waitUntilIdle()); });
}
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes)
{
    ofxtest::checkBlockSizeIndependence<Plugin> ([] (Rig& rig) { OFX_CHECK (rig.proc.waitUntilIdle()); });
}
