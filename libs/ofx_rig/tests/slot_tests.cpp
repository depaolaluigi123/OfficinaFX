// OfficinaFX - tests of the model and impulse response slots. GPLv3.
#include <ofx/test/OfxTest.h>

#include "RigTestFiles.h"

#include <ofx/rig/IrSlot.h>
#include <ofx/rig/NamEngine.h>
#include <ofx/rig/NamSlot.h>

using namespace ofxtest;
using namespace ofx::rig;
using namespace rigtest;

namespace
{
template <typename Slot>
void run (Slot& slot, Signal& l, Signal& r, int block = 256)
{
    for (size_t start = 0; start < l.size(); start += (size_t) block)
        slot.process (l.data() + start, r.data() + start, (int) std::min ((size_t) block, l.size() - start));
}

double worstDifference (const Signal& a, const Signal& b, size_t from, int delay, double gain)
{
    double worst = 0.0;
    for (size_t i = from; i < a.size(); ++i)
        worst = std::max (worst, std::abs ((double) a[i] - gain * b[i - (size_t) delay]));
    return worst;
}
/** The 5 Hz high-pass every model slot ends with, written independently as a difference equation. */
struct ReferenceHighPass
{
    double fs = 48000.0, x1 = 0.0, y1 = 0.0;
    Signal operator() (Signal s)
    {
        const double k = std::tan (kTestPi * 5.0 / fs);
        for (auto& v : s)
        {
            const double x = v;
            y1 = (x - x1 + (1.0 - k) * y1) / (1.0 + k);
            x1 = x;
            v = (float) y1;
        }
        return s;
    }
};
} // namespace

OFX_TEST (engine_loads_every_model_type)
{
    TempFolder temp;
    for (const auto& json : { gainModel (0.5f), lstmModel(), convNetModel(), waveNetModel(), slimmableModel() })
    {
        juce::String error;
        auto engine = NamEngine::load (writeModel (temp, "m.nam", json), error);
        OFX_CHECK (engine != nullptr);
        if (engine == nullptr)
        {
            std::printf ("    %s\n", error.toRawUTF8());
            continue;
        }
        OFX_CHECK (engine->sampleRate() == 48000.0);
        OFX_CHECK (engine->loudnessDb().has_value() && *engine->loudnessDb() == -18.0);
        engine->prepare (128);
        const auto in = sine (1000, 220.0, -12.0, 48000.0);
        Signal out (1000);
        OFX_CHECK (engine->process (in.data(), out.data(), 1000));
        OFX_CHECK (std::any_of (out.begin(), out.end(), [] (float v) { return v != 0.0f; }));
    }
}

OFX_TEST (engine_rejects_bad_files)
{
    TempFolder temp;
    juce::String error;
    const juce::String stereo = modelJson ("Linear", "{\"receptive_field\":1,\"bias\":false,\"in_channels\":1,\"out_channels\":2}",
                                           { 1.0f, 1.0f });
    const juce::String shortLstm = modelJson ("LSTM", "{\"num_layers\":1,\"input_size\":1,\"hidden_size\":3}", { 1.0f });
    const std::pair<const char*, juce::String> cases[] = { { "a.wav", gainModel (1.0f) }, { "a.nam", "not json" },
                                                          { "a.nam", "{}" }, { "a.nam", stereo }, { "a.nam", shortLstm } };
    for (const auto& [name, content] : cases)
    {
        error.clear();
        OFX_CHECK (NamEngine::load (writeModel (temp, name, content), error) == nullptr);
        OFX_CHECK (error.isNotEmpty());
    }
    OFX_CHECK (NamEngine::load (temp.file ("none.nam"), error) == nullptr);
}

OFX_TEST (nam_slot_states_and_passthrough)
{
    TempFolder temp;
    NamSlot slot;
    slot.prepare (sampleRate(), 256);
    OFX_CHECK (slot.getStatus() == SlotStatus::None);
    auto l = noise (2048), r = noise (2048, 0.5f, 2);
    const auto wantL = l, wantR = r;
    run (slot, l, r);
    OFX_CHECK (l == wantL && r == wantR);

    slot.setFile (temp.file ("gone.nam"));
    OFX_CHECK (slot.getStatus() == SlotStatus::Missing && slot.getFile() == temp.file ("gone.nam"));
    run (slot, l, r);
    OFX_CHECK (l == wantL && r == wantR);

    for (const auto* name : { "bad.nam", "bad.wav" })
    {
        slot.setFile (writeModel (temp, name, "rubbish"));
        OFX_CHECK (slot.waitUntilLoaded());
        OFX_CHECK (slot.getStatus() == SlotStatus::Invalid);
    }
    slot.clearFile();
    OFX_CHECK (slot.getStatus() == SlotStatus::None && slot.getLatency() == 0);
}

OFX_TEST (nam_slot_gain_latency_and_normalisation)
{
    TempFolder temp;
    const double fs = sampleRate();
    NamSlot slot;
    // loudness -24 dB: the output is raised by 6 dB
    slot.setFile (writeModel (temp, "g.nam", gainModel (0.5f, -24.0)));
    slot.prepare (fs, 256);
    OFX_CHECK (slot.getStatus() == SlotStatus::Ready);
    const int d = slot.getLatency();
    OFX_CHECK (d > 0); // neither 44.1 nor 96 kHz is the model's rate
    auto l = sine (8192, 1000.0, -12.0), r = l;
    const auto in = l;
    run (slot, l, r);
    OFX_CHECK (worstDifference (l, ReferenceHighPass { fs }(in), 1000, d, 0.5 * fromDb (6.0)) < 2.0e-4);
    OFX_CHECK (l == r);

    slot.prepare (48000.0, 256);
    OFX_CHECK (slot.getLatency() == 0);
    l = in;
    r = in;
    run (slot, l, r);
    OFX_CHECK (worstDifference (l, ReferenceHighPass {}(in), 0, 0, 0.5 * fromDb (6.0)) < 1.0e-5);
}

OFX_TEST (nam_slot_stereo_sleep_and_wake)
{
    TempFolder temp;
    NamSlot slot;
    slot.setFile (writeModel (temp, "g.nam", gainModel (0.5f)));
    slot.prepare (48000.0, 512);
    auto l = sine (96000, 500.0, -12.0, 48000.0), r = l;
    ReferenceHighPass highPassL;
    highPassL (l);
    auto highPassR = highPassL;
    run (slot, l, r, 512);
    OFX_CHECK (l == r);
    l = noise (30000, 0.5f, 3);
    r = noise (30000, 0.5f, 4);
    const auto inL = highPassL (l), inR = highPassR (r);
    run (slot, l, r, 512);
    OFX_CHECK (std::equal (r.begin(), r.begin() + 8192, l.begin()));     // muted behind the left one
    OFX_CHECK (worstDifference (r, inR, 8192 + 1024, 0, 0.5) < 1.0e-5); // then its own signal
    OFX_CHECK (worstDifference (l, inL, 0, 0, 0.5) < 1.0e-5);
}

OFX_TEST (nam_slot_removes_constant_offset)
{
    TempFolder temp;
    NamSlot slot;
    slot.setFile (writeModel (temp, "o.nam", offsetModel (0.1f)));
    slot.prepare (48000.0, 256);
    Signal l (48000), r (48000);
    run (slot, l, r);
    OFX_CHECK (l.front() > 0.09f); // the model does have the offset
    OFX_CHECK (std::abs (l.back()) < 1.0e-6f);
}

OFX_TEST (nam_slot_swaps_while_processing)
{
    TempFolder temp;
    NamSlot slot;
    slot.prepare (48000.0, 128);
    const auto a = writeModel (temp, "a.nam", gainModel (0.5f)), b = writeModel (temp, "b.nam", gainModel (0.25f));
    Signal l (128), r (128);
    float previous = 0.0f;
    bool smooth = true;
    long long position = 0;
    double energy = 0.0;
    const auto block = [&]
    {
        for (size_t i = 0; i < l.size(); ++i) // 100 Hz: slow enough to see a jump
            l[i] = r[i] = (float) (0.5 * std::sin (2.0 * kTestPi * 100.0 * (double) position++ / 48000.0));
        slot.process (l.data(), r.data(), 128);
        for (float v : l)
        {
            smooth = smooth && std::abs (v - previous) < 0.01f;
            previous = v;
            energy += (double) v * v;
        }
    };
    block();
    for (const auto& f : { a, b, a, juce::File() })
    {
        slot.setFile (f);
        OFX_CHECK (slot.waitUntilLoaded());
        for (int i = 0; i < 105; ++i) // the fade and the start of the high-pass
            block();
        energy = 0.0;
        for (int i = 0; i < 15; ++i) // 4 periods
            block();
        const double highPass = 1.0 / std::sqrt (1.0 + 0.05 * 0.05);
        const double want = f == juce::File() ? 0.5 : (f == a ? 0.25 : 0.125) * highPass;
        OFX_CHECK_NEAR (std::sqrt (2.0 * energy / (15 * 128)), want, 1.0e-4);
    }
    OFX_CHECK (smooth); // 10 ms fades: no jumps
}

OFX_TEST (ir_slot_adds_no_latency)
{
    TempFolder temp;
    const double fs = sampleRate();
    std::vector<float> response (400, 0.0f);
    response[200] = 0.25f; // beyond the first partition
    IrSlot slot;
    slot.setFile (writeWav (temp, "d.wav", response, fs));
    slot.prepare (fs, 256);
    OFX_CHECK (slot.getStatus() == SlotStatus::Ready && slot.getLatency() == 0);
    // normalised to unit energy as measured at 48 kHz
    const double gain = std::sqrt (48000.0 / fs);
    auto l = noise (4096), r = noise (4096, 0.5f, 2);
    const auto inL = l, inR = r;
    run (slot, l, r, 77);
    OFX_CHECK (worstDifference (l, inL, 200, 200, gain) < 1.0e-5);
    OFX_CHECK (worstDifference (r, inR, 200, 200, gain) < 1.0e-5);

    response[200] = 0.0f;
    response[0] = 0.25f; // first sample: the direct part
    slot.setFile (writeWav (temp, "d0.wav", response, fs));
    OFX_CHECK (slot.waitUntilLoaded());
    slot.prepare (fs, 256);
    l = inL;
    r = inR;
    run (slot, l, r);
    OFX_CHECK (worstDifference (l, inL, 1000, 0, gain) < 1.0e-5);
}

OFX_TEST (ir_slot_level_does_not_depend_on_the_host_rate)
{
    TempFolder temp;
    std::vector<float> response (4800);
    for (size_t i = 0; i < response.size(); ++i)
        response[i] = (float) (std::exp (-(double) i / 150.0) * std::sin (0.2 * (double) i));
    const auto file = writeWav (temp, "c.wav", response, 48000.0);
    double reference = 0.0;
    for (double fs : { 48000.0, 44100.0, 96000.0 })
    {
        IrSlot slot;
        slot.setFile (file);
        slot.prepare (fs, 512);
        auto l = sine ((int) fs, 1000.0, -20.0, fs), r = l;
        run (slot, l, r, 512);
        float peak = 0.0f;
        for (size_t i = l.size() / 2; i < l.size(); ++i)
            peak = std::max (peak, std::abs (l[i]));
        if (reference == 0.0)
            reference = toDb (peak);
        OFX_CHECK_NEAR (toDb (peak), reference, 0.1);
    }
}

OFX_TEST (ir_slot_long_and_bad_files)
{
    TempFolder temp;
    IrSlot slot;
    slot.prepare (sampleRate(), 512);
    slot.setFile (writeWav (temp, "long.wav", noise ((int) (2.0 * 48000.0)), 48000.0));
    OFX_CHECK (slot.waitUntilLoaded (30000));
    OFX_CHECK (slot.getStatus() == SlotStatus::Ready);
    for (const auto& f : { writeWav (temp, "zero.wav", silence (100), 48000.0), writeModel (temp, "x.wav", "rubbish"),
                           writeModel (temp, "x.nam", gainModel (1.0f)) })
    {
        slot.setFile (f);
        OFX_CHECK (slot.waitUntilLoaded());
        OFX_CHECK (slot.getStatus() == SlotStatus::Invalid);
    }
    auto l = noise (2048), r = l;
    const auto want = l;
    run (slot, l, r);
    run (slot, l, r);
    l = want;
    r = want;
    run (slot, l, r);
    OFX_CHECK (l == want && r == want);
}
