// OfficinaFX - reusable test helpers for plugin processors (derived from ofx::core::OfxProcessor). GPLv3.
//
// Every check is one line in a plugin's tests/ folder, for example:
//
//   #include <ofx/test/ProcessorTests.h>
//   #include <MyProcessor.h>
//   using P = ofx::my::MyProcessor;
//   OFX_TEST (fuzz)            { ofxtest::checkFuzz<P>(); }
//   OFX_TEST (state)           { ofxtest::checkStateRoundTrip<P>(); }
//   OFX_TEST (mono)            { ofxtest::checkMonoSwitch<P>(); }
//   OFX_TEST (translations)    { ofxtest::checkTranslations<P>(); }
//   OFX_TEST (bypass)          { ofxtest::checkBypass<P>(); }
//   OFX_TEST (editor)          { ofxtest::checkEditorRenders<P>(); }
//   OFX_TEST (param_text)      { ofxtest::checkParameterText<P>(); }
//
// The processor type must be default-constructible. For custom scenarios use ofxtest::Rig<P>.
#pragma once

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/Translations.h>
#include <ofx/test/OfxTest.h>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>

namespace ofxtest
{
/** A processor prepared at ofxtest::sampleRate() with a stereo main bus (and, if asked and if the
    processor has one, an enabled stereo sidechain bus), plus helpers to drive it with signals. */
template <class Proc>
struct Rig
{
    struct Stereo
    {
        Signal l, r;
    };

    explicit Rig (bool withSidechain = false, int maxBlock = 4096, double fs = sampleRate())
    {
        juce::AudioProcessor::BusesLayout layout;
        layout.inputBuses.add (juce::AudioChannelSet::stereo());
        if (proc.getBusCount (true) > 1)
        {
            layout.inputBuses.add (withSidechain ? juce::AudioChannelSet::stereo() : juce::AudioChannelSet::disabled());
            sidechain = withSidechain;
        }
        layout.outputBuses.add (juce::AudioChannelSet::stereo());
        OFX_CHECK (proc.setBusesLayout (layout));
        proc.setRateAndBufferSizeDetails (fs, maxBlock);
        proc.prepareToPlay (fs, maxBlock);
        buffer.setSize (sidechain ? 4 : 2, maxBlock);
    }

    ~Rig() { proc.releaseResources(); }

    /** Sets a parameter from its real (non-normalised) value; choices use the index, bools 0/1. */
    void set (const char* id, float realValue)
    {
        auto* p = proc.getState().getParameter (id);
        OFX_CHECK (p != nullptr);
        if (p != nullptr)
            p->setValueNotifyingHost (p->convertTo0to1 (realValue));
    }

    float get (const char* id) { return proc.getState().getRawParameterValue (id)->load(); }

    /** Processes in blocks cycling through `blockSizes`; returns the main output. */
    Stereo run (const Signal& inL, const Signal& inR, const Signal* scL, const Signal* scR,
                const std::vector<int>& blockSizes)
    {
        const size_t total = inL.size();
        Stereo out { Signal (total), Signal (total) };
        size_t pos = 0, k = 0;
        while (pos < total)
        {
            const int n = (int) std::min<size_t> ((size_t) blockSizes[k++ % blockSizes.size()], total - pos);
            buffer.clear();
            for (int i = 0; i < n; ++i)
            {
                buffer.setSample (0, i, inL[pos + (size_t) i]);
                buffer.setSample (1, i, inR[pos + (size_t) i]);
                if (sidechain && scL != nullptr)
                {
                    buffer.setSample (2, i, (*scL)[pos + (size_t) i]);
                    buffer.setSample (3, i, (*scR)[pos + (size_t) i]);
                }
            }
            juce::AudioBuffer<float> view (buffer.getArrayOfWritePointers(), buffer.getNumChannels(), n);
            proc.processBlock (view, midi);
            for (int i = 0; i < n; ++i)
            {
                out.l[pos + (size_t) i] = buffer.getSample (0, i);
                out.r[pos + (size_t) i] = buffer.getSample (1, i);
            }
            pos += (size_t) n;
        }
        return out;
    }

    Stereo run (const Signal& inL, const Signal& inR, const Signal* scL = nullptr, const Signal* scR = nullptr,
                int block = 480)
    {
        return run (inL, inR, scL, scR, std::vector<int> { block });
    }

    /** Same signal on both channels. */
    Stereo run (const Signal& in, int block = 480) { return run (in, in, nullptr, nullptr, block); }

    Proc proc;
    bool sidechain = false;
    juce::AudioBuffer<float> buffer;
    juce::MidiBuffer midi;
};

// ---------------------------------------------------------------------------------- fuzz
struct FuzzOptions
{
    int blocks = 2000;       ///< number of random blocks
    float bound = 64.0f;     ///< |output| must stay below this
    unsigned seed = 12345;
    bool sidechain = false;  ///< enable the sidechain bus (if any) and feed it noise
};

/** Fixed pathological signals, then `blocks` blocks with random parameters (including mono and
    bypass), random block sizes and random signal types. The output must always be finite and
    bounded, and a NaN in the input must not poison the following blocks. */
template <class Proc>
void checkFuzz (FuzzOptions o = {})
{
    Rig<Proc> rig (o.sidechain);
    std::mt19937 rng (o.seed);
    std::uniform_real_distribution<float> uni (0.0f, 1.0f);

    bool ok = true;
    auto checkBlock = [&] (const Signal& in)
    {
        const Signal sc = noise ((int) in.size(), 0.5f, 77);
        const auto out = rig.run (in, in, o.sidechain ? &sc : nullptr, o.sidechain ? &sc : nullptr, (int) in.size());
        ok = ok && isBounded (out.l, o.bound) && isBounded (out.r, o.bound);
    };

    checkBlock (silence (4096));
    checkBlock (constant (4096, 1.0e-40f));
    checkBlock (noise (4096, 1.0f, 5));
    checkBlock (constant (4096, 1.0f));
    checkBlock (constant (4096, -1.0f));
    {
        Signal impulses (4096, 0.0f);
        for (size_t i = 0; i < impulses.size(); i += 257)
            impulses[i] = 1.0f;
        checkBlock (impulses);
    }
    OFX_CHECK (ok);

    std::uniform_int_distribution<int> sizeDist (1, 4096);
    for (int b = 0; b < o.blocks && ok; ++b)
    {
        for (auto* p : rig.proc.getParameters())
            p->setValueNotifyingHost (uni (rng));

        const int n = sizeDist (rng);
        Signal in;
        switch (b % 7)
        {
            case 0: in = silence (n); break;
            case 1: in = constant (n, 1.0e-40f); break;
            case 2: in = noise (n, 1.0f, (unsigned) b); break;
            case 3: in = constant (n, 1.0f); break;
            case 4: in = silence (n); in[0] = 1.0f; break;
            case 5: in = sine (n, 50.0 + (double) (b % 97) * 150.0, -3.0); break;
            default: in = noise (n, 0.05f, (unsigned) b); break;
        }
        checkBlock (in);
    }
    OFX_CHECK (ok);

    Rig<Proc> nanRig (o.sidechain);
    Signal bad (512, 0.1f);
    bad[100] = std::numeric_limits<float>::quiet_NaN();
    bool nanOk = true;
    {
        const auto first = nanRig.run (bad, bad, nullptr, nullptr, 512);
        nanOk = nanOk && allFinite (first.l) && allFinite (first.r);
        const Signal clean = noise (2048, 0.3f, 9);
        const auto second = nanRig.run (clean, clean);
        nanOk = nanOk && allFinite (second.l) && allFinite (second.r);
    }
    OFX_CHECK (nanOk && "NaN input must not poison the output");
}

// ---------------------------------------------------------------------------------- state
/** Randomises every parameter, saves the state, restores it in a fresh instance and compares all
    parameter values. Also checks that garbage state data is ignored without crashing. */
template <class Proc>
void checkStateRoundTrip (unsigned seed = 99)
{
    Rig<Proc> a;
    std::mt19937 rng (seed);
    std::uniform_real_distribution<float> uni (0.0f, 1.0f);
    for (auto* p : a.proc.getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            rp->setValueNotifyingHost (rp->convertTo0to1 (rp->convertFrom0to1 (uni (rng))));

    juce::MemoryBlock block;
    a.proc.getStateInformation (block);

    Rig<Proc> b;
    b.proc.setStateInformation (block.getData(), (int) block.getSize());

    const auto& pa = a.proc.getParameters();
    const auto& pb = b.proc.getParameters();
    OFX_CHECK (pa.size() == pb.size());
    bool same = pa.size() == pb.size();
    for (int i = 0; i < pa.size() && same; ++i)
    {
        same = std::abs (pa[i]->getValue() - pb[i]->getValue()) < 1.0e-4f;
        if (! same)
            std::printf ("    param %s: %f vs %f\n", pa[i]->getName (32).toRawUTF8(), pa[i]->getValue(),
                         pb[i]->getValue());
    }
    OFX_CHECK (same);

    const char garbage[] = "this is not a valid state";
    b.proc.setStateInformation (garbage, (int) sizeof (garbage));
    b.proc.setStateInformation (nullptr, 0);
}

// ---------------------------------------------------------------------------------- mono
/** With the Mono switch on, different material on L and R must give identical outputs. */
template <class Proc>
void checkMonoSwitch (const char* monoId = "mono", const std::function<void (Rig<Proc>&)>& setup = {})
{
    Rig<Proc> rig;
    if (setup)
        setup (rig);
    rig.set (monoId, 1.0f);
    const auto l = sine (samples (0.5), 1000.0, -10.0);
    const auto r = noise (samples (0.5), 0.3f, 4);
    const auto out = rig.run (l, r);
    bool identical = true;
    for (size_t i = 0; i < out.l.size(); ++i)
        identical = identical && sampleNear (out.l[i], out.r[i]);
    OFX_CHECK (identical && "mono switch must give L == R");
    OFX_CHECK (peakDb (out.l) > -60.0 && "mono output is not silent");
}

/** With the settings applied by `setup`, the output must not depend on the host's block size:
    small blocks and blocks as large as the prepared maximum (some hosts use 2048 or more)
    must null against each other. Catches internal buffers sized for "typical" blocks only. */
template <class Proc>
void checkBlockSizeIndependence (const std::function<void (Rig<Proc>&)>& setup = {}, double maxNullDb = -90.0)
{
    const auto in = noise (samples (1.0), 0.5f, 11);
    std::vector<Signal> outs;
    for (std::vector<int> blocks : { std::vector<int> { 64 }, std::vector<int> { 4096 }, std::vector<int> { 2048, 1, 3000, 17 } })
    {
        Rig<Proc> rig;
        if (setup)
            setup (rig);
        outs.push_back (rig.run (in, in, nullptr, nullptr, blocks).l);
    }
    for (size_t k = 1; k < outs.size(); ++k)
    {
        const double d = nullDb (outs[k], outs[0]);
        OFX_CHECK (d < maxNullDb && "output depends on the block size");
        if (d >= maxNullDb)
            std::printf ("    block-size case %d differs from 64-sample blocks: null %.1f dB\n", (int) k, d);
    }
}

/** After the host's reset() (transport stop), the output must not depend on what was played before:
    a rig that played loud noise and one that played silence, both reset, must give the same output
    for the same following signal. Catches delay lines and filter states replaying old audio (clicks). */
template <class Proc>
void checkResetClearsState (const std::function<void (Rig<Proc>&)>& setup = {}, double maxNullDb = -90.0)
{
    const auto next = noise (samples (0.3), 0.3f, 21);
    std::vector<Signal> outs;
    for (float before : { 0.0f, 0.9f })
    {
        Rig<Proc> rig;
        if (setup)
            setup (rig);
        rig.run (noise (samples (0.5), before, 3));
        rig.proc.reset();
        outs.push_back (rig.run (next).l);
    }
    const double d = nullDb (outs[1], outs[0]);
    OFX_CHECK (d < maxNullDb && "audio from before reset() leaks into the output");
    if (d >= maxNullDb)
        std::printf ("    output after reset() depends on earlier audio: null %.1f dB\n", d);
}

// ---------------------------------------------------------------------------------- latency / bypass
/** Impulse test: with the (neutral) settings applied by `setup`, the main peak of the impulse
    response must appear at the reported latency (+/- tolerance samples). For processors whose
    default settings are not neutral, `setup` must make them so (mix, filters flat...). */
template <class Proc>
void checkLatencyMatchesImpulse (const std::function<void (Rig<Proc>&)>& setup = {}, int tolerance = 1)
{
    Rig<Proc> rig;
    if (setup)
        setup (rig);
    const int latency = rig.proc.getLatencySamples();
    const int pos = 1000;
    const auto out = rig.run (impulse (samples (0.5) + latency, pos, 0.5f), 333);
    const int measured = (int) peakPosition (out.l) - pos;
    OFX_CHECK (std::abs (measured - latency) <= tolerance);
    if (std::abs (measured - latency) > tolerance)
        std::printf ("    impulse peak delayed by %d samples, reported latency %d\n", measured, latency);
}

/** The internal bypass parameter must be the host bypass parameter (the only one), and bypassed
    audio must be the input delayed by the reported latency. `setup` may e.g. enable a latency mode. */
template <class Proc>
void checkBypass (const std::function<void (Rig<Proc>&)>& setup = {})
{
    Rig<Proc> rig;
    if (setup)
        setup (rig);

    auto* host = rig.proc.getBypassParameter();
    OFX_CHECK (host != nullptr && "getBypassParameter() must return the bypass parameter");
    int bypassCount = 0;
    for (auto* p : rig.proc.getParameters())
        if (p->getName (64).equalsIgnoreCase ("bypass"))
            ++bypassCount;
    OFX_CHECK (bypassCount == 1 && "exactly one bypass parameter must be visible to the host");

    rig.set ("bypass", 1.0f);
    const int latency = rig.proc.getLatencySamples();
    const auto in = noise (samples (0.6), 0.4f, 21);
    const auto out = rig.run (in, in, nullptr, nullptr, 333);
    double maxDiff = 0.0;
    for (size_t i = (size_t) samples (0.1); i < in.size(); ++i)
    {
        const float ref = i >= (size_t) latency ? in[i - (size_t) latency] : 0.0f;
        maxDiff = std::max (maxDiff, (double) std::abs (out.l[i] - ref));
    }
    OFX_CHECK (maxDiff < 1.0e-6 && "bypassed signal must be the input delayed by the reported latency");

    // the host-style bypass entry point must behave the same
    juce::AudioBuffer<float> buf (2, 64);
    juce::MidiBuffer midi;
    for (int i = 0; i < 64; ++i)
        buf.setSample (0, i, 0.25f), buf.setSample (1, i, -0.25f);
    rig.proc.processBlockBypassed (buf, midi);
    OFX_CHECK (std::isfinite (buf.getSample (0, 10)));
}

// ---------------------------------------------------------------------------------- translations
/** Every key in the translation table (suite + the plugin's own, registered by the processor) must
    have different, non-empty English and Italian texts; every item of every choice parameter must
    have a "choice.<item>" key; switching language must notify listeners. */
template <class Proc>
void checkTranslations()
{
    Rig<Proc> rig; // constructing the processor registers the plugin strings
    auto& t = ofx::core::Translations::get();
    const auto keys = t.getAllKeys();
    OFX_CHECK (keys.size() > 20);

    for (const auto& key : keys)
    {
        const auto en = t.text (key, ofx::Language::English);
        const auto it = t.text (key, ofx::Language::Italian);
        if (en.isEmpty() || it.isEmpty() || en == key || it == key)
        {
            OFX_CHECK (false && "missing translation");
            std::printf ("    missing EN/IT text for key '%s'\n", key.toRawUTF8());
        }
    }

    for (auto* p : rig.proc.getParameters())
        if (auto* cp = dynamic_cast<juce::AudioParameterChoice*> (p))
            for (const auto& item : cp->choices)
                if (! t.contains ("choice." + item))
                {
                    OFX_CHECK (false && "choice item without translation key");
                    std::printf ("    parameter '%s': no key 'choice.%s'\n", cp->getName (64).toRawUTF8(),
                                 item.toRawUTF8());
                }

    struct Counter : juce::ChangeListener
    {
        void changeListenerCallback (juce::ChangeBroadcaster*) override { ++count; }
        int count = 0;
    } listener;
    t.addChangeListener (&listener);
    t.setLanguage (ofx::Language::English, false);
    const int before = listener.count;
    t.setLanguage (ofx::Language::Italian, false);
    OFX_CHECK (listener.count == before + 1);
    // host-visible parameter names always stay English
    for (auto* p : rig.proc.getParameters())
        OFX_CHECK (p->getName (64).isNotEmpty());
    t.setLanguage (ofx::Language::English, false);
    t.removeChangeListener (&listener);
}

// ---------------------------------------------------------------------------------- parameters
/** Every parameter must have a name, a non-empty text at its default and at both ends, and the
    text must parse back into the 0..1 range. */
template <class Proc>
void checkParameterText()
{
    Rig<Proc> rig;
    for (auto* p : rig.proc.getParameters())
    {
        OFX_CHECK (p->getName (64).isNotEmpty());
        for (float v : { 0.0f, p->getDefaultValue(), 1.0f })
        {
            const auto text = p->getText (v, 32);
            OFX_CHECK (text.isNotEmpty());
            const float back = p->getValueForText (text);
            OFX_CHECK (std::isfinite (back) && back >= 0.0f && back <= 1.0f);
        }
    }
}

/** Loads every factory preset and processes noise: the output must be finite and bounded.
    Requires `proc.getPresets()` (a core::PresetManager&). */
template <class Proc>
void checkPresetsProcess()
{
    Rig<Proc> rig;
    auto& presets = rig.proc.getPresets();
    OFX_CHECK (presets.getNumFactory() > 0);
    for (int i = 0; i < presets.getNumFactory(); ++i)
    {
        OFX_CHECK (presets.loadPreset (i));
        const auto out = rig.run (noise (2048, 0.3f, 4), noise (2048, 0.3f, 5));
        OFX_CHECK (isBounded (out.l) && isBounded (out.r));
    }
}

// ---------------------------------------------------------------------------------- editor
/** Renders the editor into an image (no window). */
template <class Proc>
juce::Image renderEditor (Rig<Proc>& rig, int width = 0, int height = 0)
{
    std::unique_ptr<juce::AudioProcessorEditor> editor (rig.proc.createEditor());
    if (editor == nullptr)
        return {};
    if (width > 0 && height > 0)
        editor->setSize (width, height);
    return editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
}

/** The editor must be creatable, paint something non-uniform in both languages, and be destroyed
    cleanly. If the environment variable OFX_SNAPSHOT_DIR is set, PNG files are written there. */
template <class Proc>
void checkEditorRenders()
{
    Rig<Proc> rig;
    auto& t = ofx::core::Translations::get();
    for (auto language : { ofx::Language::English, ofx::Language::Italian })
    {
        t.setLanguage (language, false);
        const auto image = renderEditor (rig);
        OFX_CHECK (image.isValid() && image.getWidth() > 100 && image.getHeight() > 50);
        if (! image.isValid())
            continue;

        int distinct = 0;
        const auto first = image.getPixelAt (1, 1);
        for (int y = 0; y < image.getHeight(); y += 7)
            for (int x = 0; x < image.getWidth(); x += 7)
                distinct += image.getPixelAt (x, y) != first ? 1 : 0;
        OFX_CHECK (distinct > 40 && "editor paints only a flat colour");

        const auto dir = juce::SystemStats::getEnvironmentVariable ("OFX_SNAPSHOT_DIR", {});
        if (dir.isNotEmpty())
        {
            const auto file = juce::File (dir).getChildFile (rig.proc.getName() + (language == ofx::Language::Italian ? "_it.png" : "_en.png"));
            file.getParentDirectory().createDirectory();
            file.deleteFile();
            juce::FileOutputStream stream (file);
            if (stream.openedOk())
                juce::PNGImageFormat().writeImageToStream (image, stream);
        }
    }
    t.setLanguage (ofx::Language::English, false);
}
} // namespace ofxtest
