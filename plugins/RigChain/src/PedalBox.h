// OfficinaFX Rig Chain - one place of the chain in the editor. GPLv3.
#pragma once

#include "EqPanel.h"
#include "RigChainProcessor.h"

#include <ofx/gui/FilePicker.h>
#include <ofx/gui/LanguageAware.h>
#include <ofx/gui/OfxLookAndFeel.h>
#include <ofx/gui/Theme.h>

#include <functional>
#include <memory>

namespace ofx::rigchain
{
/** Every popup menu of the plugin: a child of the editor, so it always lies inside the plugin window. */
juce::PopupMenu::Options menuOptions (juce::Component& target);

/** FilePicker drawn for a narrow space: only the file name (and the "x"). */
class CompactFile : public gui::FilePicker
{
public:
    CompactFile (juce::Colour accent, const char* emptyKey);
    void paint (juce::Graphics&) override;

private:
    juce::Colour colour;
    const char* key;
};

/** Caption, small rotary and value text of one pedal knob. */
class PedalKnob : public juce::Component
{
public:
    PedalKnob (RigChainProcessor&, int position, int index);
    void setDefinition (const KnobDef&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void setDimmed (bool dimmed) { setAlpha (dimmed ? 0.45f : 1.0f); }
    juce::String getCaption() const;
    juce::String getValueText() const;

private:
    RigChainProcessor& proc;
    const int position, index;
    KnobDef def;
    juce::Slider slider;
    std::unique_ptr<juce::SliderParameterAttachment> attachment;
};

class PedalBox : public juce::Component,
                 public juce::SettableTooltipClient,
                 public juce::DragAndDropTarget,
                 private gui::LanguageAware
{
public:
    PedalBox (RigChainProcessor&, int position, std::function<void()> chainChanged);

    /** `showAdd`: an empty place shows the "+" box (else only a faint outline). */
    void refresh (bool showAdd);

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    bool isInterestedInDragSource (const SourceDetails&) override;
    void itemDragEnter (const SourceDetails&) override;
    void itemDragExit (const SourceDetails&) override;
    void itemDropped (const SourceDetails&) override;

    int getType() const noexcept { return type; }
    /** The name on top of the box: in smaller type down to 9.5, and where even that is too wide a short
        form (the tooltip and the menu keep the full name). */
    struct Title
    {
        juce::String text;
        juce::Font font;
        juce::Rectangle<int> area;
        bool shortened = false;
    };
    static constexpr float kTitleSqueeze = 0.85f; ///< the narrowest the letters are drawn
    Title title() const;
    /** The sliders of an equaliser pedal (nullptr before the place ever held one). */
    EqPanel* getEqPanel() noexcept { return eqPanel.get(); }
    /** What a tap of the TAP button does (`timeMs` = now). */
    void tap (double timeMs);
    /** The menu of the box: the pedal types, or what can be done with the pedal. */
    void showMenu();
    /** Menu of a knob shown as a text button (steps), and of the delay's subdivision. */
    void showChoiceMenu (int knob);
    void showDivisionMenu();
    /** The entry chosen in the menu of a knob (1 = the first). */
    void choose (int knob, int result);
    /** The button of a transistor, tube or version choice. */
    juce::TextButton& getTypeButton() noexcept { return typeButton; }
    /** The arrows of the rotary's speed: towards Brake (`faster` false) or towards Fast. */
    juce::Button& getSpeedArrow (bool faster) noexcept { return faster ? fasterArrow : slowerArrow; }
    /** The speed named between them. */
    juce::String getSpeedName() const;

    std::function<void (int position)> onInserted; ///< a new pedal is there: bring it into view
    std::function<void()> onNoRoom;                ///< the section cannot take the pedal

private:
    void languageChanged() override;
    void rebuild();
    void refreshButtons();
    /** The knobs of the present type shown as menu buttons at the sides of the footswitch. */
    juce::Range<int> buttonKnobs() const noexcept;
    PedalKnob& knob (int index);
    void stepSpeed (int direction);
    void addTypes (juce::PopupMenu&) const;

    struct Footswitch : juce::Button
    {
        Footswitch() : juce::Button ("footswitch") { setClickingTogglesState (true); }
        void paintButton (juce::Graphics&, bool highlighted, bool down) override;
    };

    struct Arrow : juce::Button
    {
        explicit Arrow (bool toTheRight) : juce::Button (toTheRight ? "faster" : "slower"), right (toTheRight) {}
        void paintButton (juce::Graphics&, bool highlighted, bool down) override;
        const bool right;
    };

    RigChainProcessor& proc;
    const int position;
    std::function<void()> changed;
    int type = -1, speedStep = 0; ///< speedStep: of the rotary (brake, slow, fast)
    bool addVisible = false, isOn = true, dragOver = false;
    float tunerHz = 0.0f, reference = 440.0f;
    double taps[4] = {};
    int numTaps = 0;

    Footswitch footswitch;
    std::unique_ptr<juce::ButtonParameterAttachment> footAttachment;
    juce::TextButton remove { "x" }, tapButton, divisionButton, typeButton;
    Arrow slowerArrow { false }, fasterArrow { true };
    std::array<juce::TextButton, 6> choiceButtons; ///< see buttonKnobs()
    std::unique_ptr<EqPanel> eqPanel;
    std::array<std::unique_ptr<PedalKnob>, kMaxKnobs> knobs; ///< made when a type first needs them
    CompactFile file;
};
} // namespace ofx::rigchain
