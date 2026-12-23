#pragma once
#include "Typography.h"
#include "Palette.h"

namespace shapershell::ui
{
    // Dark look for ShaperShell's own controls, menus and dialogs, from the Palette.
    class ShellLookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        ShellLookAndFeel();
        void applyPalette();
        void setKeyboardNavigation (bool active) { keyboardNavigation = active; }
        bool showsFocus (const juce::Component& c) const { return keyboardNavigation && c.hasKeyboardFocus (false); }
        juce::Font getTextButtonFont (juce::TextButton&, int) override { return type::control(); }
        juce::Font getPopupMenuFont() override { return type::chip(); }
        juce::Rectangle<int> getTooltipBounds (const juce::String&, juce::Point<int>, juce::Rectangle<int>) override;
        void drawTooltip (juce::Graphics&, const juce::String&, int, int) override;
        int getPopupMenuBorderSize() override { return 4; }
        void getIdealPopupMenuItemSize (const juce::String&, bool, int, int&, int&) override;
        void drawPopupMenuBackground (juce::Graphics&, int, int) override;
        void drawPopupMenuItemWithOptions (juce::Graphics&, const juce::Rectangle<int>&, bool,
                                           const juce::PopupMenu::Item&, const juce::PopupMenu::Options&) override;
        void drawPopupMenuSectionHeader (juce::Graphics&, const juce::Rectangle<int>&, const juce::String&) override;
        void fillTextEditorBackground (juce::Graphics&, int, int, juce::TextEditor&) override;
        void drawTextEditorOutline (juce::Graphics&, int, int, juce::TextEditor&) override;
        void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    private:
        bool keyboardNavigation = false;
    };

    void drawMore (juce::Graphics&, juce::Point<float> centre, float diameter);
    void drawChevron (juce::Graphics&, juce::Point<float> centre, float angle);
    class IconButton : public juce::Button
    {
    public:
        enum class Icon { Refresh, Close, Dice, Heart, Back, Forward, Previous, Next, Gear, More, Menu };
        IconButton (const juce::String& name, Icon);
        void paintButton (juce::Graphics&, bool over, bool down) override;
    private:
        const Icon icon;
    };

    void drawFavourite (juce::Graphics&, juce::Rectangle<float>, bool favourite, bool over, bool down, bool outlined);
    // A heart outline (or filled) fitted into `area`.
    juce::Path heartPath (juce::Rectangle<float> area);
}
