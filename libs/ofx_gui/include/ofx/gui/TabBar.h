// OfficinaFX - tab bar for multi-page editors. GPLv3.
#pragma once

#include <ofx/gui/LanguageAware.h>
#include <ofx/gui/Theme.h>

#include <functional>
#include <vector>

namespace ofx::gui
{
/** Row of text tabs. The labels are ofx::tr keys. The plugin shows/hides its page components in
    onChange:

        tabs.onChange = [this] (int page) { pageA.setVisible (page == 0); pageB.setVisible (page == 1); }; */
class TabBar : public juce::Component, private LanguageAware
{
public:
    TabBar (std::vector<juce::String> labelKeys, juce::Colour accent = theme::copper);

    void setSelected (int index, bool notify = false);
    int getSelected() const noexcept { return selected; }
    int getNumTabs() const noexcept { return (int) keys.size(); }

    std::function<void (int)> onChange;

    /** Tab under an x coordinate (-1 outside), for equally wide tabs. */
    static int tabAtX (float x, float totalWidth, int numTabs) noexcept;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    void languageChanged() override { repaint(); }

    std::vector<juce::String> keys;
    juce::Colour accent;
    int selected = 0;
};
} // namespace ofx::gui
