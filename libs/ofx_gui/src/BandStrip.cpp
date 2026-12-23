#include <ofx/gui/BandStrip.h>

namespace ofx::gui
{
using namespace theme;

namespace
{
constexpr int kHeader = 22, kToggleHeight = 20;
}

BandStrip::BandStrip (APVTS& state, int number, juce::Colour c, const juce::String& soloId, const juce::String& muteId,
                      const juce::String& bypassId, const juce::String& key)
    : titleKey (key), bandNumber (number), colour (c)
{
    auto add = [&] (std::unique_ptr<OfxToggle>& slot, const juce::String& id, const char* textKey)
    {
        if (id.isEmpty())
            return;
        slot = std::make_unique<OfxToggle> (state, id, textKey, colour);
        addAndMakeVisible (*slot);
    };
    add (solo, soloId, "gui.solo");
    add (mute, muteId, "gui.mute");
    add (bypass, bypassId, "gui.bypassBand");
}

juce::Rectangle<int> BandStrip::getContentArea() const
{
    int toggles = 0;
    for (auto* t : { solo.get(), mute.get(), bypass.get() })
        toggles += t != nullptr ? 1 : 0;
    return getLocalBounds().reduced (4).withTrimmedTop (kHeader).withTrimmedBottom (toggles * kToggleHeight + 2);
}

void BandStrip::resized()
{
    auto r = getLocalBounds().reduced (6, 0).withTrimmedBottom (3);
    for (auto* t : { bypass.get(), mute.get(), solo.get() })
        if (t != nullptr)
            t->setBounds (r.removeFromBottom (kToggleHeight));
}

void BandStrip::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (panel);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (border);
    g.drawRoundedRectangle (r, 6.0f, 1.0f);

    g.setColour (colour);
    g.fillRoundedRectangle (r.getX() + 1.0f, r.getY() + 1.0f, r.getWidth() - 2.0f, 4.0f, 2.0f);
    g.setColour (text);
    g.setFont (juce::Font (11.0f, juce::Font::bold));
    const auto title = titleKey.isNotEmpty() ? tr (titleKey) + " " + juce::String (bandNumber) : juce::String (bandNumber);
    g.drawText (title, getLocalBounds().removeFromTop (kHeader).withTrimmedTop (4), juce::Justification::centred, false);
}
} // namespace ofx::gui
