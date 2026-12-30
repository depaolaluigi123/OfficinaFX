#include <ofx/gui/OfxEditorBase.h>

namespace ofx::gui
{
OfxEditorBase::OfxEditorBase (juce::AudioProcessor& p, int w, int h, int maxBaseWidth)
    : juce::AudioProcessorEditor (p), baseW (w), baseH (h), maxW (maxBaseWidth > w ? maxBaseWidth : 0)
{
    setLookAndFeel (&lookAndFeel);
    addAndMakeVisible (content);
    content.setBounds (0, 0, baseW, baseH);

    setResizable (true, true);
    setResizeLimits ((int) (baseW * 0.75), (int) (baseH * 0.75), (maxW > 0 ? maxW : baseW) * 2, baseH * 2);
    if (auto* c = getConstrainer(); c != nullptr && maxW == 0)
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

void OfxEditorBase::paint (juce::Graphics& g)
{
    if (maxW > 0) // around the centred content; a fixed editor is covered by it
        g.fillAll (theme::background);
}

void OfxEditorBase::resized()
{
    if (maxW > 0)
    {
        const float scale = juce::jmin ((float) getWidth() / (float) baseW, (float) getHeight() / (float) baseH);
        if (scale <= 0.0f)
            return;
        const int width = juce::jlimit (baseW, maxW, juce::roundToInt ((float) getWidth() / scale));
        content.setTransform (juce::AffineTransform::scale (scale).translated (
            juce::jmax (0.0f, ((float) getWidth() - (float) width * scale) * 0.5f),
            juce::jmax (0.0f, ((float) getHeight() - (float) baseH * scale) * 0.5f)));
        content.setBounds (0, 0, width, baseH);
        layoutWidthChanged (width);
        return;
    }
    const float scale = (float) getWidth() / (float) baseW;
    content.setTransform (juce::AffineTransform::scale (scale));
    content.setBounds (0, 0, baseW, baseH);
}
} // namespace ofx::gui
