#pragma once
#include "Palette.h"

namespace shapershell::ui
{
    // Dark look for ShaperShell's own controls, menus and dialogs, from the Palette.
    class ShellLookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        ShellLookAndFeel();
        void applyPalette();
        juce::Font getTextButtonFont (juce::TextButton&, int) override { return juce::Font (juce::FontOptions (12.0f)); }
        juce::Font getPopupMenuFont() override { return juce::Font (juce::FontOptions (13.0f)); }
        void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    };

    // Small square buttons drawn as icons: refresh, collapse, expand, dice, previous, next, gear.
    class IconButton : public juce::Button
    {
    public:
        enum class Icon { Refresh, Collapse, Expand, Dice, Previous, Next, Gear };
        IconButton (const juce::String& name, Icon);
        void setIcon (Icon i) { icon = i; repaint(); }
        void paintButton (juce::Graphics&, bool over, bool down) override;
    private:
        Icon icon;
    };

    // A heart outline (or filled) fitted into `area`.
    juce::Path heartPath (juce::Rectangle<float> area);
}
