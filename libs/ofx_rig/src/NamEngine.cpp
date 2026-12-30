// OfficinaFX - one mono neural model loaded from a .nam file. The only file that includes the model library. GPLv3.
#include <ofx/rig/NamEngine.h>

#include "NAM/container.h"
#include "NAM/convnet.h"
#include "NAM/get_dsp.h"
#include "NAM/linear.h"
#include "NAM/lstm.h"
#include "NAM/model_config.h"
#include "NAM/sequential.h"
#include "NAM/slimmable.h"
#include "NAM/wavenet/model.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace ofx::rig
{
namespace
{
/** The model types register themselves in static initialisers, but the linker leaves those source files out of a
    static library unless something uses them. Registering here does not depend on that. */
void registerModelTypes()
{
    static const bool done = []
    {
        auto& registry = nam::ConfigParserRegistry::instance();
        const auto add = [&registry] (const char* name, nam::ConfigParserFunction create)
        {
            if (! registry.has (name)) // it may have registered itself
                registry.registerParser (name, std::move (create));
        };
        add ("Linear", nam::linear::create_config);
        add ("ConvNet", nam::convnet::create_config);
        add ("LSTM", nam::lstm::create_config);
        add ("WaveNet", nam::wavenet::create_config);
        add ("SlimmableContainer", nam::container::create_config);
        add ("Sequential", nam::sequential::create_config);
        return true;
    }();
    juce::ignoreUnused (done);
}

/** The library reads the weights of these two types without checking how many there are. */
bool weightCountIsRight (const nlohmann::json& model)
{
    const auto architecture = model.at ("architecture").get<std::string>();
    if (architecture == "SlimmableContainer")
    {
        for (const auto& sub : model.at ("config").at ("submodels"))
            if (! weightCountIsRight (sub.at ("model")))
                return false;
        return true;
    }
    if (architecture != "LSTM" && architecture != "ConvNet")
        return true;

    const auto& config = model.at ("config");
    const auto read = [&config] (const char* key, long long fallback)
    {
        const long long v = config.value (key, fallback);
        return v >= 1 && v <= 4096 ? v : 0LL;
    };
    const auto actual = (long long) model.at ("weights").size();
    const auto in = read ("in_channels", 1), out = read ("out_channels", 1);
    if (in == 0 || out == 0)
        return false;

    if (architecture == "LSTM")
    {
        const auto layers = read ("num_layers", 0), input = read ("input_size", 0), hidden = read ("hidden_size", 0);
        if (layers == 0 || input == 0 || hidden == 0)
            return false;
        long long expected = out * hidden + out;
        for (long long i = 0; i < layers; ++i)
            expected += 4 * hidden * ((i == 0 ? input : hidden) + hidden) + 6 * hidden;
        return actual == expected;
    }

    const auto channels = read ("channels", 0);
    const auto groups = read ("groups", 1);
    const bool batchNorm = config.at ("batchnorm").get<bool>();
    const auto blocks = (long long) config.at ("dilations").size();
    if (channels == 0 || groups == 0 || blocks == 0 || blocks > 64)
        return false;
    long long expected = out * channels + out;
    for (long long i = 0; i < blocks; ++i)
        expected += 2 * channels * (i == 0 ? in : channels) / groups + (batchNorm ? 4 * channels + 1 : channels);
    return actual == expected;
}
} // namespace

struct NamEngine::Impl
{
    std::unique_ptr<nam::DSP> model;
    std::vector<float> input, output;
    double rate = 48000.0;
    std::optional<double> loudness;
};

NamEngine::NamEngine (std::unique_ptr<Impl> i) : impl (std::move (i)) {}
NamEngine::~NamEngine() = default;

std::unique_ptr<NamEngine> NamEngine::load (const juce::File& file, juce::String& error)
{
    error.clear();
    if (! file.hasFileExtension ("nam"))
    {
        error = "File type not supported";
        return nullptr;
    }
    if (! file.existsAsFile() || file.getSize() > 256 * 1024 * 1024)
    {
        error = "The file cannot be read";
        return nullptr;
    }
    try
    {
        registerModelTypes();
        const auto json = nlohmann::json::parse (file.loadFileAsString().toStdString());
        if (! weightCountIsRight (json))
        {
            error = "The number of weights does not match the model";
            return nullptr;
        }
        nam::DspLoadOptions options;
        options.prewarm = false; // prepare() does it

        auto state = std::make_unique<Impl>();
        state->model = nam::get_dsp (json, options);
        if (state->model == nullptr || state->model->NumInputChannels() != 1 || state->model->NumOutputChannels() != 1)
        {
            error = "Only mono models are supported";
            return nullptr;
        }
        if (auto* slimmable = dynamic_cast<nam::SlimmableModel*> (state->model.get()))
            slimmable->SetSlimmableSize (1.0);
        const double rate = state->model->GetExpectedSampleRate();
        if (rate >= 1000.0 && rate <= 768000.0)
            state->rate = rate;
        if (state->model->HasLoudness())
            state->loudness = state->model->GetLoudness();
        std::unique_ptr<NamEngine> engine (new NamEngine (std::move (state)));
        engine->prepare (512);
        return engine;
    }
    catch (const std::exception& e)
    {
        error = e.what();
    }
    catch (...)
    {
        error = "The model cannot be loaded";
    }
    return nullptr;
}

void NamEngine::prepare (int maxBlockSize)
{
    const int block = std::max (1, maxBlockSize);
    impl->input.assign ((size_t) block, 0.0f);
    impl->output.assign ((size_t) block, 0.0f);
    impl->model->Reset (impl->rate, block);
}

bool NamEngine::process (const float* input, float* output, int numSamples) noexcept
{
    const int block = (int) impl->input.size();
    bool finite = true;
    for (int start = 0; start < numSamples; start += block)
    {
        const int n = std::min (block, numSamples - start);
        std::copy (input + start, input + start + n, impl->input.begin());
        float* in = impl->input.data();
        float* out = impl->output.data();
        impl->model->process (&in, &out, n);
        for (int i = 0; i < n; ++i)
            finite = finite && std::isfinite (out[i]);
        std::copy (out, out + n, output + start);
    }
    if (! finite)
        std::fill (output, output + numSamples, 0.0f);
    return finite;
}

double NamEngine::sampleRate() const noexcept { return impl->rate; }
std::optional<double> NamEngine::loudnessDb() const noexcept { return impl->loudness; }
} // namespace ofx::rig
