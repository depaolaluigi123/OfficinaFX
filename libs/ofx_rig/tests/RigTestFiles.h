// OfficinaFX - files the rig tests make for themselves: tiny .nam models with our own numbers and short
// impulse responses. No third-party material. GPLv3.
#pragma once

#include <juce_audio_formats/juce_audio_formats.h>

#include <memory>
#include <vector>

namespace rigtest
{
/** A folder of its own, deleted when the test ends. */
struct TempFolder
{
    juce::File folder = juce::File::getSpecialLocation (juce::File::tempDirectory)
                            .getChildFile ("ofx_rig_tests_" + juce::Uuid().toString());
    TempFolder() { folder.createDirectory(); }
    ~TempFolder() { folder.deleteRecursively(); }
    juce::File file (const juce::String& name) const { return folder.getChildFile (name); }
};

inline juce::String modelJson (const juce::String& architecture, const juce::String& config, const std::vector<float>& weights,
                               double loudness = -18.0, int sampleRate = 48000)
{
    juce::StringArray w;
    for (float v : weights)
        w.add (juce::String (v, 6));
    return "{\"version\":\"0.5.4\",\"architecture\":\"" + architecture + "\",\"config\":" + config + ",\"weights\":["
           + w.joinIntoString (",") + "],\"metadata\":{\"loudness\":" + juce::String (loudness, 3)
           + "},\"sample_rate\":" + juce::String (sampleRate) + "}";
}

/** Small numbers in -0.3..0.3, the same on every run. */
inline std::vector<float> smallWeights (int count)
{
    std::vector<float> w;
    for (int i = 0; i < count; ++i)
        w.push_back (0.3f * (float) std::sin (1.7 * i + 0.4));
    return w;
}

/** A model with a constant output: weights { 0, offset }. */
inline juce::String offsetModel (float offset)
{
    return modelJson ("Linear", "{\"receptive_field\":1,\"bias\":true}", { 0.0f, offset });
}

/** A model that only multiplies by `gain` (a linear model with one tap). */
inline juce::String gainModel (float gain, double loudness = -18.0, int sampleRate = 48000)
{
    return modelJson ("Linear", "{\"receptive_field\":1,\"bias\":false}", { gain }, loudness, sampleRate);
}

inline juce::String lstmModel()
{
    const int hidden = 3;
    return modelJson ("LSTM", "{\"num_layers\":1,\"input_size\":1,\"hidden_size\":3}",
                      smallWeights (4 * hidden * (1 + hidden) + 6 * hidden + hidden + 1));
}

inline juce::String convNetModel()
{
    // two blocks of kernel 2 with 2 channels and a bias, then the head
    return modelJson ("ConvNet", "{\"channels\":2,\"dilations\":[1,2],\"batchnorm\":false,\"activation\":\"Tanh\"}",
                      smallWeights ((4 + 2) + (8 + 2) + (2 + 1)));
}

inline juce::String waveNetModel()
{
    const juce::String config = "{\"layers\":[{\"input_size\":1,\"condition_size\":1,\"channels\":2,\"head_size\":1,"
                                "\"kernel_size\":3,\"dilations\":[1,2],\"activation\":\"Tanh\",\"gated\":false,"
                                "\"head_bias\":false}],\"head\":null,\"head_scale\":1.0}";
    auto w = smallWeights (2 + 2 * (14 + 2 + 6) + 2);
    w.push_back (1.0f); // head scale
    return modelJson ("WaveNet", config, w);
}

inline juce::String slimmableModel()
{
    return modelJson ("SlimmableContainer",
                      "{\"submodels\":[{\"max_value\":0.5,\"model\":" + gainModel (0.25f) + "},{\"max_value\":1.0,\"model\":"
                          + gainModel (0.5f) + "}]}",
                      {});
}

inline juce::File writeModel (const TempFolder& temp, const juce::String& name, const juce::String& json)
{
    const auto f = temp.file (name);
    f.replaceWithText (json);
    return f;
}

inline juce::File writeWav (const TempFolder& temp, const juce::String& name, const std::vector<float>& data, double sampleRate)
{
    const auto f = temp.file (name);
    f.deleteFile();
    auto stream = std::make_unique<juce::FileOutputStream> (f);
    juce::WavAudioFormat format;
    std::unique_ptr<juce::AudioFormatWriter> writer (format.createWriterFor (stream.get(), sampleRate, 1, 32, {}, 0));
    if (writer != nullptr)
    {
        stream.release(); // the writer owns it now
        const float* channels[] = { data.data() };
        writer->writeFromFloatArrays (channels, 1, (int) data.size());
    }
    return f;
}
} // namespace rigtest
