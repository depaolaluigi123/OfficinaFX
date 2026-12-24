#pragma once

#include "ClickReducerEngine.h"
#include "ClickReducerGraphData.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>

namespace ofx::clickreducer
{
class ClickReducerProcessor : public core::OfxProcessor
{
public:
    ClickReducerProcessor();

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    void setStateInformation (const void* data, int sizeInBytes) override;
    core::PresetManager& getPresets() noexcept override { return presets; }
    ColumnFifo& getColumnFifo() noexcept { return columns; }

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void onHostReset() noexcept override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();
    EngineParams readParams() const;
    void publishColumns (bool both);
    bool takeMerged (int c, Column& out) noexcept;

    std::atomic<float>* p[20] = {};
    Channel channels[2];  // first stage
    Channel channels2[2]; // second stage (double pass), a pure delay for the sections that are not doubled
    std::vector<float> inDelay[2];
    int delayMask = 0, delayPos = 0, delaySamples = 0;
    ColumnFifo columns;
    core::PresetManager presets;
};
} // namespace ofx::clickreducer
