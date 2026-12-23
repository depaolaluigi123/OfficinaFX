#include <ofx/gui/OfxEditorBase.h>

namespace ofx::gui
{
OfxEditorBase::OfxEditorBase (juce::AudioProcessor& p, int w, int h)
    : juce::AudioProcessorEditor (p), baseW (w), baseH (h)
{
    setLookAndFeel (&lookAndFeel);
    addAndMakeVisible (content);
    content.setBounds (0, 0, baseW, baseH);

    setResizable (true, true);
    setResizeLimits ((int) (baseW * 0.75), (int) (baseH * 0.75), baseW * 2, baseH * 2);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) baseW / (double) baseH);
}

OfxEditorBase::~OfxEditorBase()
{
    setLookAndFeel (nullptr);
}

void OfxEditorBase::finishSetup()
{
    setSize (baseW, baseH);
}

void OfxEditorBase::resized()
{
    const float scale = (float) getWidth() / (float) baseW;
    content.setTransform (juce::AffineTransform::scale (scale));
    content.setBounds (0, 0, baseW, baseH);
}
} // namespace ofx::gui
