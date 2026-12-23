// Officina EnvelopeFX - envelope view: the targets swept by one envelope, echoes and the running position.
#pragma once

#include "EnvelopeFXProcessor.h"

#include <ofx/gui/Theme.h>

namespace ofx::envelopefx
{
class EnvView : public juce::Component
{
public:
    EnvView (EnvelopeFXProcessor& p, juce::Colour accentColour) : proc (p), accent (accentColour) {}
    void paint (juce::Graphics&) override;

private:
    float get (const char* id) const { return proc.getState().getRawParameterValue (id)->load(); }
    EnvelopeFXProcessor& proc;
    juce::Colour accent;
};
} // namespace ofx::envelopefx
