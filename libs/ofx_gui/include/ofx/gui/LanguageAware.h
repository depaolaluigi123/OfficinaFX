// OfficinaFX - mixin that calls languageChanged() when the suite language changes. GPLv3.
#pragma once

#include <ofx/core/Translations.h>

namespace ofx::gui
{
class LanguageAware : private juce::ChangeListener
{
public:
    LanguageAware() { core::Translations::get().addChangeListener (this); }
    ~LanguageAware() override { core::Translations::get().removeChangeListener (this); }

protected:
    virtual void languageChanged() = 0;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override { languageChanged(); }
};
} // namespace ofx::gui
