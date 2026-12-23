// Officina Chorus - animated view of the voices.
#pragma once

#include "ChorusProcessor.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace ofx::chorus
{
/** Delay time of every voice over one cycle of the slow LFO (left channel bright, right channel faint), with a dot
    per voice that moves along its curve at the current LFO phase. Reads the parameters and the processor's phase. */
class ChorusView : public juce::Component
{
public:
    explicit ChorusView (ChorusProcessor& processor);
    void paint (juce::Graphics&) override;

    /** Delay (ms) of tap `k` for channel `c` at LFO phase x (cycles); for the editor and the tests. */
    static double tapDelayMs (const Params& p, int k, int c, double x) noexcept;

private:
    Params readParams() const;

    ChorusProcessor& proc;
    juce::Path path;
    juce::Colour accent;
};
} // namespace ofx::chorus
