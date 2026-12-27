// Officina Neural Amp - tests. The model and impulse response files are made by the tests themselves. GPLv3.
#include <ofx/test/ProcessorTests.h>

#include "../../../libs/ofx_rig/tests/RigTestFiles.h"

#include <NeuralAmpIds.h>
#include <NeuralAmpProcessor.h>

#include <ofx/gui/FilePicker.h>

using namespace ofxtest;
using namespace rigtest;
using namespace ofx::neuralAmp;
using Plugin = NeuralAmpProcessor;
using ofx::rig::SlotStatus;

namespace
{
float peakOf (const Signal& s, size_t from)
{
    float peak = 0.0f;
    for (size_t i = from; i < s.size(); ++i)
        peak = std::max (peak, std::abs (s[i]));
    return peak;
}
} // namespace

OFX_TEST (fuzz)
{
    FuzzOptions o;
    o.blocks = 300;
    o.bound = 1.0e5f; // gain, compressor, EQ and level can add up to some 80 dB
    checkFuzz<Plugin> (o);
}

OFX_TEST (fuzz_with_files)
{
    TempFolder temp;
    Rig<Plugin> rig;
    rig.proc.setNamFile (writeModel (temp, "g.nam", gainModel (0.5f)));
    rig.proc.setIrFile (writeWav (temp, "c.wav", noise (2000, 0.2f), 48000.0));
    OFX_CHECK (rig.proc.waitForFiles());
    std::mt19937 rng (7);
    std::uniform_real_distribution<float> uni (0.0f, 1.0f);
    bool ok = true;
    for (int block = 0; block < 300 && ok; ++block)
    {
        for (auto* p : rig.proc.getParameters())
            p->setValueNotifyingHost (uni (rng));
        const auto in = noise (1 + (int) (rng() % 2000), 1.0f, (unsigned) block);
        const auto out = rig.run (in, in, nullptr, nullptr, 512);
        ok = allFinite (out.l) && allFinite (out.r);
    }
    OFX_CHECK (ok);
}

OFX_TEST (state) { checkStateRoundTrip<Plugin>(); }
OFX_TEST (mono) { checkMonoSwitch<Plugin>(); }
OFX_TEST (bypass) { checkBypass<Plugin>(); }
OFX_TEST (translations) { checkTranslations<Plugin>(); }
OFX_TEST (parameter_text) { checkParameterText<Plugin>(); }
OFX_TEST (presets) { checkPresetsProcess<Plugin>(); }
OFX_TEST (editor) { checkEditorRenders<Plugin>(); }

OFX_TEST (defaults_leave_the_signal_bit_exact)
{
    Rig<Plugin> rig;
    OFX_CHECK (rig.get (ids::gateOn) == 0.0f && rig.get (ids::compOn) == 0.0f && rig.get (ids::eqOn) == 1.0f);
    OFX_CHECK (rig.get (ids::gain) == 5.0f && rig.get (ids::level) == 5.0f && rig.get (ids::reverb) == 0.0f);
    OFX_CHECK (rig.get (ids::gateThreshold) == 5.0f && rig.get (ids::compThreshold) == 5.0f && rig.get (ids::reverbType) == 0.0f);
    const auto l = noise (samples (0.3), 0.8f, 1), r = noise (samples (0.3), 0.8f, 2);
    const auto out = rig.run (l, r);
    OFX_CHECK (out.l == l && out.r == r);
    OFX_CHECK (rig.proc.getLatencySamples() == 0);
}

OFX_TEST (gain_level_and_eq_laws)
{
    const auto in = sine (samples (0.5), 1000.0, -30.0);
    const size_t half = in.size() / 2;
    for (const auto& [id, value, db] : { std::tuple (ids::gain, 10.0f, 20.0), std::tuple (ids::gain, 0.0f, -20.0),
                                         std::tuple (ids::level, 10.0f, 20.0), std::tuple (ids::level, 0.0f, -20.0) })
    {
        Rig<Plugin> rig;
        rig.set (id, value);
        const auto out = rig.run (in);
        OFX_CHECK_NEAR (toDb (peakOf (out.l, half) / peakOf (in, half)), db, 0.05);
    }
    Rig<Plugin> rig;
    rig.set (ids::treble, 10.0f);
    rig.set (ids::eqOn, 0.0f);
    OFX_CHECK (rig.run (in).l == in);
}

OFX_TEST (compressor_and_gate)
{
    const size_t tail = (size_t) samples (0.8);
    {
        Rig<Plugin> rig;
        rig.set (ids::compOn, 1.0f); // threshold -20 dB, 4:1: a -4 dB sine comes out about 12 dB lower
        const auto in = sine (samples (1.0), 1000.0, -4.0);
        const auto out = rig.run (in);
        OFX_CHECK_NEAR (toDb (peakOf (out.l, tail) / peakOf (in, tail)), -12.0, 1.5);
    }
    Rig<Plugin> rig;
    rig.set (ids::gateOn, 1.0f); // threshold -50 dB
    const auto quiet = sine (samples (2.0), 500.0, -70.0), loud = sine (samples (1.0), 500.0, -20.0);
    OFX_CHECK (peakOf (rig.run (quiet).l, (size_t) samples (1.8)) < 1.0e-6f);
    OFX_CHECK_NEAR (toDb (peakOf (rig.run (loud).l, tail)), -20.0, 0.1);
}

OFX_TEST (model_latency_matches_the_impulse)
{
    TempFolder temp;
    const auto model = writeModel (temp, "g.nam", gainModel (1.0f));
    checkLatencyMatchesImpulse<Plugin> ([&] (Rig<Plugin>& rig)
    {
        rig.proc.setNamFile (model);
        OFX_CHECK (rig.proc.waitForFiles());
        rig.proc.prepareToPlay (sampleRate(), 4096);
        OFX_CHECK (rig.proc.getLatencySamples() > 0);
    }, 0);
}

OFX_TEST (files_are_saved_with_the_state)
{
    TempFolder temp;
    const auto model = writeModel (temp, "g.nam", gainModel (0.5f));
    const auto cab = writeWav (temp, "c.wav", impulse (64, 0, 0.5f), sampleRate());
    juce::MemoryBlock state;
    {
        Rig<Plugin> rig;
        rig.proc.setNamFile (model);
        rig.proc.setIrFile (cab);
        rig.proc.getPresets().loadPreset (1); // presets leave the files alone
        OFX_CHECK (rig.proc.getNamFile() == model && rig.proc.getIrFile() == cab);
        rig.proc.getStateInformation (state);
    }
    Rig<Plugin> rig;
    rig.proc.setStateInformation (state.getData(), (int) state.getSize());
    OFX_CHECK (rig.proc.waitForFiles());
    OFX_CHECK (rig.proc.getNamFile() == model && rig.proc.getNamStatus() == SlotStatus::Ready);
    OFX_CHECK (rig.proc.getIrFile() == cab && rig.proc.getIrStatus() == SlotStatus::Ready);

    // the files have gone: they stay set, are reported and the signal still passes
    model.deleteFile();
    cab.deleteFile();
    Rig<Plugin> other;
    other.proc.setStateInformation (state.getData(), (int) state.getSize());
    OFX_CHECK (other.proc.getNamStatus() == SlotStatus::Missing && other.proc.getIrStatus() == SlotStatus::Missing);
    OFX_CHECK (other.proc.getNamFile() == model);
    other.proc.getPresets().loadPreset (0);
    const auto in = noise (4096);
    other.run (in);
    OFX_CHECK (other.run (in).l == in);
    other.proc.setNamFile ({});
    other.proc.setIrFile ({});
    OFX_CHECK (other.proc.getNamStatus() == SlotStatus::None && other.proc.getIrStatus() == SlotStatus::None);
}

OFX_TEST (invalid_and_wrong_files)
{
    TempFolder temp;
    Rig<Plugin> rig;
    rig.proc.setNamFile (writeModel (temp, "bad.nam", "rubbish"));
    rig.proc.setIrFile (writeModel (temp, "model.nam", gainModel (1.0f))); // wrong type for the cabinet
    OFX_CHECK (rig.proc.waitForFiles());
    OFX_CHECK (rig.proc.getNamStatus() == SlotStatus::Invalid && rig.proc.getIrStatus() == SlotStatus::Invalid);
    const auto in = noise (4096);
    rig.run (in);
    OFX_CHECK (rig.run (in).l == in);
}
