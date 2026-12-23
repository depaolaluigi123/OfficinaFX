// OfficinaFX - factory + user presets. GPLv3.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <utility>
#include <vector>

namespace ofx::core
{
/** Parameter values are in real (non-normalised) units; choices and bools use their index/0-1.
    Parameters not listed keep their default value. */
struct FactoryPreset
{
    juce::String name;
    std::vector<std::pair<juce::String, float>> values;
};

class PresetManager
{
public:
    using APVTS = juce::AudioProcessorValueTreeState;

    static constexpr const char* kPresetProperty = "ofxPreset";

    PresetManager (APVTS& state, const juce::String& pluginName, std::vector<FactoryPreset> factoryPresets);

    /** Factory presets first, then user presets found on disk. */
    juce::StringArray getAllNames() const;
    int getNumFactory() const noexcept { return (int) factory.size(); }
    void refreshUserPresets();

    bool loadPreset (int index);
    bool saveUserPreset (const juce::String& name);
    void step (int delta);

    juce::String getCurrentName() const;
    int getCurrentIndex() const;

    juce::File getUserFolder() const;

    /** Parameters that presets never touch (suite-wide settings). */
    void setExcludedIds (juce::StringArray ids) { excluded = std::move (ids); }

private:
    void applyValues (const std::vector<std::pair<juce::String, float>>& values);
    static std::vector<std::pair<juce::String, float>> readPresetFile (const juce::File& file);

    APVTS& apvts;
    juce::String pluginName;
    std::vector<FactoryPreset> factory;
    juce::Array<juce::File> userFiles;
    juce::StringArray excluded { "mono", "bypass" };
};
} // namespace ofx::core
