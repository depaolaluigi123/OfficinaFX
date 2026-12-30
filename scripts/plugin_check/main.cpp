// plugin_check: loads ONE finished .vst3 or .lv2 bundle as a host and checks it. The format comes
// from the extension of the bundle.
//
//   plugin_check [--no-editor] [--seed N] <path to the .vst3 or .lv2>
//
// Prints one line per check ("PASS name: detail" / "FAIL name: reason") and exits 0 when every
// check passed, 1 otherwise (2 for a usage error). Setting OFX_CHECK_NO_EDITOR=1 (or the older
// OFX_VST3_NO_EDITOR=1) is the same as --no-editor. On GitHub Actions (GITHUB_ACTIONS=true) the
// editor check is skipped too: its machines may not be able to open windows (the macOS runner aborts
// there). The processing time is printed for information only and never fails.
#include <juce_audio_processors/juce_audio_processors.h>

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <random>
#include <vector>

#if defined(__linux__)
 #include <dlfcn.h>
#endif
#if ! defined(_WIN32)
 #include <stdlib.h> // setenv, unsetenv
#endif

namespace
{
#if defined(__linux__)
// JUCE expects these X11 atoms to exist already, because the window manager of a real desktop
// creates them. A virtual display (xvfb) has no window manager, and the editor would stop with a
// BadAtom error. The connection stays open on purpose: the server may forget the atoms without it.
void createWindowManagerAtoms()
{
    void* x11 = dlopen("libX11.so.6", RTLD_NOW);
    if (x11 == nullptr)
        return;
    const auto open = reinterpret_cast<void* (*)(const char*)>(dlsym(x11, "XOpenDisplay"));
    const auto intern = reinterpret_cast<unsigned long (*)(void*, const char*, int)>(dlsym(x11, "XInternAtom"));
    void* display = open != nullptr && intern != nullptr ? open(nullptr) : nullptr;
    if (display == nullptr)
        return;
    for (const char* name : { "WM_PROTOCOLS", "WM_TAKE_FOCUS", "WM_DELETE_WINDOW", "_NET_WM_PING",
                              "WM_CHANGE_STATE", "WM_STATE", "_NET_WM_WINDOW_TYPE", "_NET_WM_STATE",
                              "_NET_WM_STATE_HIDDEN" })
        intern(display, name, 0);
}
#endif

using Instance = std::unique_ptr<juce::AudioPluginInstance>;

int failures = 0;

void report(bool ok, const char* name, const juce::String& detail)
{
    std::printf("%s %s: %s\n", ok ? "PASS" : "FAIL", name, detail.toRawUTF8());
    std::fflush(stdout);
    if (!ok)
        ++failures;
}

constexpr double maxPeak = 63.0957;   // +36 dBFS
constexpr double minRmsDb = -60.0;
constexpr double inputRms = 0.1;      // -20 dBFS

double toDb(double x) { return 20.0 * std::log10(std::max(x, 1.0e-12)); }

struct Stats
{
    bool finite = true;
    double peak = 0.0, sumSq = 0.0;
    double count = 0.0;
    double rmsDb() const { return toDb(std::sqrt(sumSq / std::max(count, 1.0))); }
};

void accumulate(Stats& s, const juce::AudioBuffer<float>& b)
{
    for (int c = 0; c < b.getNumChannels(); ++c)
    {
        const float* d = b.getReadPointer(c);
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const double v = d[i];
            if (!std::isfinite(v)) { s.finite = false; continue; }
            s.peak = std::max(s.peak, std::abs(v));
            s.sumSq += v * v;
            s.count += 1.0;
        }
    }
}

// Drives one plugin instance. Keeps its own random generator so every run is repeatable.
// Set once by the scan: the plugin under test is an instrument (it is played instead of fed with noise).
bool testingInstrument = false;

struct Driver
{
    Instance& inst;
    std::mt19937& rng;
    double sampleRate = 44100.0;
    int blockSize = 512;
    double processSeconds = 0.0, audioSeconds = 0.0;
    juce::AudioBuffer<float> buffer;
    juce::MidiBuffer midi;

    const bool instrument;

    Driver(Instance& i, std::mt19937& r) : inst(i), rng(r), instrument(testingInstrument) {}

    void prepare(double sr, int bs)
    {
        sampleRate = sr;
        blockSize = bs;
        inst->setRateAndBufferSizeDetails(sr, bs);
        inst->prepareToPlay(sr, bs);
        buffer.setSize(std::max({ inst->getTotalNumInputChannels(), inst->getTotalNumOutputChannels(), 2 }), bs);
    }

    // noise: -20 dBFS RMS gaussian; otherwise silence. onBlock is called before every block.
    template <typename F>
    Stats run(int blocks, bool noise, F&& onBlock)
    {
        Stats s;
        std::normal_distribution<float> gauss(0.0f, (float) inputRms);
        for (int n = 0; n < blocks; ++n)
        {
            onBlock(n);
            for (int c = 0; c < buffer.getNumChannels(); ++c)
            {
                float* d = buffer.getWritePointer(c);
                for (int i = 0; i < blockSize; ++i)
                    d[i] = noise ? gauss(rng) : 0.0f;
            }
            midi.clear();
            // an instrument plays a chord where an effect receives noise
            if (instrument && n == 0)
                for (int key : { 48, 55, 64 })
                    midi.addEvent(noise ? juce::MidiMessage::noteOn(1, key, (juce::uint8) 100) : juce::MidiMessage::noteOff(1, key), 0);
            const auto t0 = std::chrono::steady_clock::now();
            inst->processBlock(buffer, midi);
            processSeconds += std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
            audioSeconds += blockSize / sampleRate;
            accumulate(s, buffer);
        }
        return s;
    }
    Stats run(int blocks, bool noise) { return run(blocks, noise, [](int) {}); }
    int blocksFor(double seconds) const { return std::max(2, (int) std::ceil(seconds * sampleRate / blockSize)); }
};

void randomiseParameters(Instance& inst, std::mt19937& rng, bool all)
{
    auto& params = inst->getParameters();
    if (params.isEmpty())
        return;
    std::uniform_real_distribution<float> u(0.0f, 1.0f);
    const int n = all ? params.size() : 1 + (int) (rng() % 4);
    for (int k = 0; k < n; ++k)
    {
        auto* p = params[all ? k : (int) (rng() % (unsigned) params.size())];
        const float r = u(rng);
        p->setValue(r < 0.15f ? 0.0f : (r > 0.85f ? 1.0f : u(rng)));   // extremes are more interesting
    }
}

std::vector<float> readParameters(Instance& inst)
{
    std::vector<float> v;
    for (auto* p : inst->getParameters())
        v.push_back(p->getValue());
    return v;
}

Instance create(juce::AudioPluginFormat& fmt, const juce::PluginDescription& d, double sr, int bs, juce::String& err)
{
    return fmt.createInstanceFromDescription(d, sr, bs, err);
}

// Sets an environment variable of this process and puts the old value back when it goes away.
struct ScopedEnvironmentVariable
{
    juce::String name, oldValue;
    bool existed = false;

    ScopedEnvironmentVariable(const juce::String& n, const juce::String& value) : name(n)
    {
        const juce::String missing("\x01missing");
        oldValue = juce::SystemStats::getEnvironmentVariable(name, missing);
        existed = oldValue != missing;
        set(value);
    }
    ~ScopedEnvironmentVariable() { existed ? set(oldValue) : unset(); }

    void set(const juce::String& value)
    {
       #if defined(_WIN32)
        _wputenv_s(name.toWideCharPointer(), value.toWideCharPointer()); // also changes the Win32 environment
       #else
        setenv(name.toRawUTF8(), value.toRawUTF8(), 1);
       #endif
    }
    void unset()
    {
       #if defined(_WIN32)
        _wputenv_s(name.toWideCharPointer(), L"");
       #else
        unsetenv(name.toRawUTF8());
       #endif
    }
};

// The LV2 host loads, as soon as it is created, every bundle in the standard LV2 folders, and when two
// bundles have the same plugin URI the first one wins: an installed copy of the plugin under test
// would hide the bundle given on the command line. While the host is created, the variables that
// name the user's LV2 folders (~/.lv2, ~/Library/Audio/Plug-Ins/LV2, %APPDATA%\LV2,
// %COMMONPROGRAMFILES%\LV2) point at an empty folder. The folders of the system (/usr/lib/lv2,
// /Library/Audio/Plug-Ins/LV2...) cannot be redirected: the scan check explains it when that happens.
std::unique_ptr<juce::AudioPluginFormat> makeLv2Format()
{
    const juce::File empty = juce::File::getSpecialLocation(juce::File::tempDirectory)
                                 .getNonexistentChildFile("plugin_check_lv2_", "", false);
    empty.createDirectory();
    std::unique_ptr<juce::AudioPluginFormat> fmt;
    {
       #if defined(_WIN32)
        ScopedEnvironmentVariable appData("APPDATA", empty.getFullPathName());
        ScopedEnvironmentVariable common("COMMONPROGRAMFILES", empty.getFullPathName());
       #else
        ScopedEnvironmentVariable home("HOME", empty.getFullPathName());
       #endif
        fmt = std::make_unique<juce::LV2PluginFormat>();
    }
    empty.deleteRecursively();
    return fmt;
}

bool setStereo(Instance& inst)
{
    if (inst->getTotalNumInputChannels() == 2 && inst->getTotalNumOutputChannels() == 2)
        return true;
    auto layout = inst->getBusesLayout();
    if (inst->getBusCount(true) > 0)  layout.getChannelSet(true, 0) = juce::AudioChannelSet::stereo();
    if (inst->getBusCount(false) > 0) layout.getChannelSet(false, 0) = juce::AudioChannelSet::stereo();
    inst->setBusesLayout(layout);
    return inst->getTotalNumInputChannels() == 2 && inst->getTotalNumOutputChannels() == 2;
}

juce::String fmt1(double v) { return juce::String(v, 1); }

// Some plugins finish a change on their message thread (Graphic EQ: Flatten) and report it to the
// host, which handles it in its message loop. A real host runs that loop all the time; here it must
// be run before new values are set and before the result is read.
void settle() { juce::MessageManager::getInstance()->runDispatchLoopUntil(200); }

void checkEditor(Instance& inst)
{
    if (!inst->hasEditor())
    {
        report(false, "editor", "the plugin has no editor");
        return;
    }
    std::unique_ptr<juce::AudioProcessorEditor> ed(inst->createEditorIfNeeded());
    if (ed == nullptr)
    {
        report(false, "editor", "createEditor returned nothing");
        return;
    }
    const int w = ed->getWidth(), h = ed->getHeight();
    const bool plausible = w >= 100 && w <= 4000 && h >= 50 && h <= 3000;
    ed->setVisible(true);
    ed->addToDesktop(juce::ComponentPeer::windowHasTitleBar);
    juce::MessageManager::getInstance()->runDispatchLoopUntil(250);
    ed.reset();
    juce::MessageManager::getInstance()->runDispatchLoopUntil(50);
    report(plausible, "editor", "opened and closed, size " + juce::String(w) + "x" + juce::String(h)
                                    + (plausible ? "" : " is not plausible (100..4000 x 50..3000)"));
}

void runChecks(const juce::File& bundle, bool withEditor, unsigned seed)
{
    std::printf("plugin_check: %s (seed %u)\n", bundle.getFullPathName().toRawUTF8(), seed);
    std::mt19937 rng(seed);

    const bool lv2 = bundle.hasFileExtension(".lv2");
    std::unique_ptr<juce::AudioPluginFormat> format;
    if (lv2)
        format = makeLv2Format();
    else
        format = std::make_unique<juce::VST3PluginFormat>();
    auto& fmt = *format;
    juce::OwnedArray<juce::PluginDescription> found;
    fmt.findAllTypesForFile(found, bundle.getFullPathName());

    // ---- scan
    if (found.size() != 1)
    {
        report(false, "scan", "found " + juce::String(found.size()) + " plugins, expected exactly 1"
                                  + (lv2 && found.isEmpty() ? juce::String(" (is a plugin with the same URI installed in a system LV2 folder?)") : juce::String()));
        return;
    }
    const auto& d = *found[0];
    testingInstrument = d.isInstrument;
    // JUCE's LV2 host knows only the class lv2:GeneratorPlugin: read the plugin's own declaration
    if (lv2)
        for (const auto& ttl : bundle.findChildFiles(juce::File::findFiles, false, "*.ttl"))
            testingInstrument = testingInstrument || ttl.loadFileAsString().contains("lv2:InstrumentPlugin");
    const bool scanOk = d.name.startsWith("Officina ") && d.manufacturerName == "OfficinaFX";
    report(scanOk, "scan", "name '" + d.name + "', manufacturer '" + d.manufacturerName + "', "
                               + (testingInstrument ? "instrument" : "effect"));

    // ---- instantiate
    juce::String err;
    auto inst = create(fmt, d, 44100.0, 512, err);
    if (inst == nullptr)
    {
        report(false, "instantiate", "failed: " + err);
        return;
    }
    report(true, "instantiate", "ok");
    if (testingInstrument)
        report(inst->acceptsMidi(), "instrument", inst->acceptsMidi() ? "accepts MIDI" : "listed as an instrument but does not accept MIDI");
    report(setStereo(inst), "stereo",
           juce::String(inst->getTotalNumInputChannels()) + " in / " + juce::String(inst->getTotalNumOutputChannels()) + " out");

    Driver drv(inst, rng);
    drv.prepare(44100.0, 512);
    const int latency = inst->getLatencySamples();
    report(latency >= 0, "latency", juce::String(latency) + " samples");

    // ---- parameters
    {
        auto& params = inst->getParameters();
        juce::StringArray problems;
        for (auto* p : params)
        {
            const juce::String name = p->getName(256);
            const float v = p->getValue();
            if (name.isEmpty())                       problems.add("parameter " + juce::String(p->getParameterIndex()) + " has an empty name");
            else if (!(v >= 0.0f && v <= 1.0f))       problems.add(name + " value " + juce::String(v) + " is outside 0..1");
            else if (p->getText(v, 128).isEmpty())    problems.add(name + " has an empty value text");
        }
        const bool countOk = params.size() >= 1;
        if (!countOk)
            problems.insert(0, "the plugin has no parameters");
        if (problems.size() > 3)
            problems.removeRange(3, problems.size());
        report(problems.isEmpty(), "parameters",
               problems.isEmpty() ? juce::String(params.size()) + " parameters" : problems.joinIntoString("; "));
    }

    // ---- audio at several rates and block sizes, default settings
    {
        double procTotal = 0.0, audioTotal = 0.0;
        for (double sr : { 44100.0, 48000.0, 96000.0 })
            for (int bs : { 64, 333, 1024 })
            {
                juce::String where = juce::String((int) sr) + " Hz, block " + juce::String(bs);
                Instance fresh = create(fmt, d, sr, bs, err);
                if (fresh == nullptr)
                {
                    report(false, "audio", where + ": cannot create an instance: " + err);
                    continue;
                }
                setStereo(fresh);
                Driver dr(fresh, rng);
                dr.prepare(sr, bs);
                const Stats noise = dr.run(dr.blocksFor(0.4), true);
                const Stats quiet = dr.run(dr.blocksFor(0.2), false);
                juce::String why;
                if (!noise.finite)                  why = "non-finite output with noise";
                else if (noise.peak > maxPeak)      why = "peak " + fmt1(toDb(noise.peak)) + " dBFS is above +36";
                else if (noise.rmsDb() < minRmsDb)  why = "output " + fmt1(noise.rmsDb()) + " dBFS RMS is below -60";
                else if (!quiet.finite)             why = "non-finite output with silence";
                report(why.isEmpty(), "audio", where + ": " + (why.isEmpty() ? "output " + fmt1(noise.rmsDb()) + " dBFS RMS, peak " + fmt1(toDb(noise.peak)) + " dBFS" : why));
                procTotal += dr.processSeconds;
                audioTotal += dr.audioSeconds;
            }
        std::printf("INFO cpu: %.2f %% of real time (information only)\n", 100.0 * procTotal / std::max(audioTotal, 1.0e-9));
    }

    // ---- random parameter changes during processing
    {
        Driver dr(inst, rng);
        dr.prepare(44100.0, 256);
        Stats total;
        for (int pass = 0; pass < 3; ++pass)
        {
            const Stats s = dr.run(150, pass != 2, [&](int n) { randomiseParameters(inst, rng, n % 50 == 0); });
            total.finite = total.finite && s.finite;
            total.peak = std::max(total.peak, s.peak);
        }
        juce::String why;
        if (!total.finite)              why = "non-finite output";
        else if (total.peak > maxPeak)  why = "peak " + fmt1(toDb(total.peak)) + " dBFS is above +36";
        report(why.isEmpty(), "random-params", why.isEmpty() ? "peak " + fmt1(toDb(total.peak)) + " dBFS" : why);
    }

    // ---- state: save, load in a second instance, compare the parameters
    {
        Driver dr(inst, rng);
        dr.prepare(44100.0, 512);
        settle(); // the changes of the previous check must not arrive after the new values
        randomiseParameters(inst, rng, true);
        dr.run(20, true);
        settle();
        juce::MemoryBlock state;
        inst->getStateInformation(state);
        // Read AFTER processing: parameters that reset themselves (triggers) are back at rest.
        const auto before = readParameters(inst);

        juce::String why;
        Instance second = create(fmt, d, 44100.0, 512, err);
        if (second == nullptr)
            why = "cannot create the second instance: " + err;
        else
        {
            setStereo(second);
            Driver dr2(second, rng);
            dr2.prepare(44100.0, 512);
            second->setStateInformation(state.getData(), (int) state.getSize());
            dr2.run(4, true);
            const auto after = readParameters(second);
            if (state.getSize() == 0)
                why = "the saved state is empty";
            else if (before.size() != after.size())
                why = "parameter count differs";
            else
            {
                std::vector<size_t> differ;
                for (size_t i = 0; i < before.size(); ++i)
                    // A stepped value that the plugin rounds to its own step (the host cannot know the step)
                    // shows up as the same value text on both sides.
                    if (std::abs(before[i] - after[i]) > 0.002f
                        && inst->getParameters()[(int) i]->getText(before[i], 128)
                               != second->getParameters()[(int) i]->getText(after[i], 128))
                        differ.push_back(i);

                // LV2: the host formats the values itself (the plugin's step and text are unknown to it), and
                // a value that the plugin changes by itself (rounded to its step, Flatten in the Graphic EQ,
                // the fader of the Auto Level) reaches the host only with the next processed block. Such a
                // difference is the plugin's own value, not a lost one, if the first instance shows the same
                // value after loading its own state. A plugin that ignores its state still fails: the first
                // instance keeps the random values while the second one has the defaults.
                if (lv2 && !differ.empty())
                {
                    inst->setStateInformation(state.getData(), (int) state.getSize());
                    dr.run(4, true);
                    settle();
                    const auto reloaded = readParameters(inst);
                    std::vector<size_t> still;
                    for (size_t i : differ)
                        if (std::abs(reloaded[i] - after[i]) > 0.002f
                            && inst->getParameters()[(int) i]->getText(reloaded[i], 128)
                                   != second->getParameters()[(int) i]->getText(after[i], 128))
                            still.push_back(i);
                    differ = still;
                }

                // LV2: a value set by the host that the plugin rounds to its own step stays unrounded on the
                // host side (the plugin does not send it back). Probe it: give the second instance the first
                // one's values, carry its state into a third instance, and accept the difference if the third
                // one ends up with the same value as the second: the plugin rounded it, nothing was lost.
                if (lv2 && !differ.empty())
                {
                    for (size_t i : differ)
                        second->getParameters()[(int) i]->setValue(before[i]);
                    dr2.run(4, true);
                    settle();
                    juce::MemoryBlock probeState;
                    second->getStateInformation(probeState);
                    if (Instance third = create(fmt, d, 44100.0, 512, err))
                    {
                        setStereo(third);
                        Driver dr3(third, rng);
                        dr3.prepare(44100.0, 512);
                        third->setStateInformation(probeState.getData(), (int) probeState.getSize());
                        dr3.run(4, true);
                        settle();
                        const auto probed = readParameters(third);
                        std::vector<size_t> still;
                        for (size_t i : differ)
                            if (std::abs(probed[i] - after[i]) > 0.002f)
                                still.push_back(i);
                        differ = still;
                    }
                }

                for (size_t k = 0; k < differ.size() && k < 3; ++k)
                {
                    const size_t i = differ[k];
                    why << (k ? "; " : "") << second->getParameters()[(int) i]->getName(64)
                        << " " << juce::String(before[i], 4) << " -> " << juce::String(after[i], 4);
                }
            }
        }
        report(why.isEmpty(), "state", why.isEmpty() ? "saved " + juce::String((int) state.getSize()) + " bytes, parameters restored" : why);
    }

    // ---- presets (LV2 only): the factory presets are listed in the manifest as pset:Preset, the
    // host loads them by name (the host's order follows the manifest URIs, not the plugin's), every
    // preset sets the parameters the plugin reports and "Default" brings back the default values.
    if (lv2)
    {
        juce::String why;
        int n = 0;
        Instance p = create(fmt, d, 44100.0, 512, err);
        if (p == nullptr)
            why = "cannot create an instance: " + err;
        else
        {
            setStereo(p);
            Driver dr(p, rng);
            dr.prepare(44100.0, 512);
            // Parameter changes the plugin makes reach the host on the next run(), then the message thread.
            auto load = [&](int k) { p->setCurrentProgram(k); dr.run(4, false); settle(); };
            auto differs = [](const std::vector<float>& a, const std::vector<float>& b) {
                for (size_t i = 0; i < a.size() && i < b.size(); ++i)
                    if (std::abs(a[i] - b[i]) > 0.002f)
                        return true;
                return a.size() != b.size();
            };
            dr.run(4, false);
            settle();
            const auto defaults = readParameters(p);
            n = p->getNumPrograms();
            juce::StringArray names;
            int changing = 0, defaultIndex = -1;
            if (n == 0)
                why = "no presets in the manifest";
            for (int k = 0; k < n && why.isEmpty(); ++k)
            {
                const juce::String name = p->getProgramName(k);
                if (name.isEmpty())
                    why = "preset " + juce::String(k) + " has an empty name";
                else if (names.contains(name))
                    why = "two presets are named '" + name + "'";
                names.add(name);
                if (name == "Default")
                    defaultIndex = k;
                load(k);
                if (differs(readParameters(p), defaults))
                    ++changing;
            }
            if (why.isEmpty() && n > 1 && changing == 0)
                why = juce::String(n) + " presets, but none changes a parameter";
            if (why.isEmpty() && defaultIndex >= 0)
            {
                load(defaultIndex);
                const auto after = readParameters(p);
                for (size_t i = 0; i < after.size() && i < defaults.size() && why.isEmpty(); ++i)
                    if (std::abs(after[i] - defaults[i]) > 0.002f)
                        why = "'Default' leaves " + p->getParameters()[(int) i]->getName(64) + " at "
                              + juce::String(after[i], 4) + " instead of " + juce::String(defaults[i], 4);
            }
            p->releaseResources();
        }
        report(why.isEmpty(), "presets", why.isEmpty() ? juce::String(n) + " presets, each one loaded" : why);
    }

    // ---- release and prepare again
    {
        Driver dr(inst, rng);
        inst->releaseResources();
        dr.prepare(48000.0, 128);
        const Stats s = dr.run(30, true);
        report(s.finite && s.peak <= maxPeak, "reprepare", s.finite ? "peak " + fmt1(toDb(s.peak)) + " dBFS" : "non-finite output");
    }

    // ---- create and destroy 5 times
    {
        juce::String why;
        for (int i = 0; i < 5 && why.isEmpty(); ++i)
        {
            Instance t = create(fmt, d, 44100.0, 256, err);
            if (t == nullptr) { why = "round " + juce::String(i + 1) + ": " + err; break; }
            setStereo(t);
            Driver dr(t, rng);
            dr.prepare(44100.0, 256);
            const Stats s = dr.run(5, true);
            if (!s.finite) why = "round " + juce::String(i + 1) + ": non-finite output";
            t->releaseResources();
        }
        report(why.isEmpty(), "lifecycle", why.isEmpty() ? "5 create/destroy rounds" : why);
    }

    // ---- editor
    if (withEditor)
        checkEditor(inst);
    else
        std::printf("INFO editor: skipped (--no-editor, OFX_CHECK_NO_EDITOR or GitHub Actions)\n");

    inst.reset();
}
} // namespace

int main(int argc, char** argv)
{
    bool withEditor = true;
    unsigned seed = 12345;
    juce::String path;
    for (const char* name : { "OFX_CHECK_NO_EDITOR", "OFX_VST3_NO_EDITOR" })
        if (const char* env = std::getenv(name))
            if (env[0] != '\0' && env[0] != '0')
                withEditor = false;
    if (const char* ci = std::getenv("GITHUB_ACTIONS"))
        if (juce::String(ci) == "true")
            withEditor = false;
    for (int i = 1; i < argc; ++i)
    {
        const juce::String a(argv[i]);
        if (a == "--no-editor")                         withEditor = false;
        else if (a == "--seed" && i + 1 < argc)         seed = (unsigned) juce::String(argv[++i]).getIntValue();
        else if (a.startsWith("--"))                    { std::fprintf(stderr, "unknown option %s\n", argv[i]); return 2; }
        else                                            path = a;
    }
    if (path.isEmpty())
    {
        std::fprintf(stderr, "usage: plugin_check [--no-editor] [--seed N] <plugin.vst3 | plugin.lv2>\n");
        return 2;
    }
    const juce::File bundle = juce::File::getCurrentWorkingDirectory().getChildFile(path);
    if (!bundle.exists())
    {
        report(false, "bundle", "does not exist: " + bundle.getFullPathName());
        return 1;
    }

   #if defined(__linux__)
    if (withEditor)
        createWindowManagerAtoms();
   #endif
    juce::ScopedJuceInitialiser_GUI init;
    try
    {
        runChecks(bundle, withEditor, seed);
    }
    catch (const std::exception& e)
    {
        report(false, "exception", e.what());
    }
    catch (...)
    {
        report(false, "exception", "unknown exception");
    }
    std::printf("%s: %d check(s) failed\n", failures == 0 ? "RESULT PASS" : "RESULT FAIL", failures);
    std::fflush(stdout);
    return failures == 0 ? 0 : 1;
}
