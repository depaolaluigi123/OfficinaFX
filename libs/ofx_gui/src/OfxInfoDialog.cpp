// OfficinaFX - small dialog with the logo, a title, a text and an OK button. GPLv3.
#include <ofx/gui/OfxInfoDialog.h>

#include <ofx/core/Translations.h>
#include <ofx/gui/Logo.h>
#include <ofx/gui/Theme.h>

namespace ofx::gui
{
namespace
{
    constexpr int kWidth = 420, kMargin = 20, kLogo = 96, kTitleH = 26, kButtonW = 90, kButtonH = 28;

    class InfoContent : public juce::Component
    {
    public:
        InfoContent (const juce::String& title, const juce::String& text)
            : titleText (title), logo (createLogoDrawable())
        {
            juce::AttributedString s;
            s.setJustification (juce::Justification::topLeft);
            s.append (text, juce::Font (14.0f), theme::text);
            body.createLayout (s, (float) (kWidth - 2 * kMargin));

            bodyTop = kMargin + kLogo + 10 + kTitleH + 10;
            setSize (kWidth, bodyTop + (int) std::ceil (body.getHeight()) + 20 + kButtonH + kMargin);

            ok.setButtonText (ofx::tr ("button.ok"));
            ok.setColour (juce::TextButton::buttonColourId, theme::copper);
            ok.setColour (juce::TextButton::textColourOffId, theme::background);
            ok.onClick = [this]
            {
                if (auto* w = findParentComponentOfClass<juce::DialogWindow>())
                    w->exitModalState (0);
            };
            addAndMakeVisible (ok);
        }

        void paint (juce::Graphics& g) override
        {
            g.fillAll (theme::background);
            if (logo != nullptr)
                logo->drawWithin (g, juce::Rectangle<float> ((float) (kWidth - kLogo) * 0.5f, (float) kMargin,
                                                             (float) kLogo, (float) kLogo),
                                  juce::RectanglePlacement::centred, 1.0f);
            g.setColour (theme::text);
            g.setFont (juce::Font (17.0f, juce::Font::bold));
            g.drawText (titleText, kMargin, kMargin + kLogo + 10, kWidth - 2 * kMargin, kTitleH,
                        juce::Justification::centred, true);
            body.draw (g, juce::Rectangle<float> ((float) kMargin, (float) bodyTop, (float) (kWidth - 2 * kMargin),
                                                  (float) getHeight()));
        }

        void resized() override
        {
            ok.setBounds ((getWidth() - kButtonW) / 2, getHeight() - kMargin - kButtonH, kButtonW, kButtonH);
        }

    private:
        juce::String titleText;
        std::unique_ptr<juce::Drawable> logo;
        juce::TextLayout body;
        int bodyTop = 0;
        juce::TextButton ok;
    };
} // namespace

void showInfoDialog (const juce::String& title, const juce::String& text, juce::Component* around)
{
    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned (new InfoContent (title, text));
    options.dialogTitle = title;
    options.dialogBackgroundColour = theme::background;
    options.componentToCentreAround = around;
    options.escapeKeyTriggersCloseButton = true;
    options.useNativeTitleBar = false;
    options.resizable = false;
    options.launchAsync();
}
} // namespace ofx::gui
