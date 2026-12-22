#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace shapershell::ui
{
    // The browser's colours, in sRGB from browser capture B (docs/shaperbox-design-system.md).
    struct Palette
    {
        juce::Colour background { 0xff0f0f12 }, panel { 0xff18181b }, bar { 0xff1e1e22 },
                     chip { 0xff38383c }, line { 0xff38383b }, text { 0xfff2f2f2 },
                     textDim { 0xffafafb2 }, textFaint { 0xff89898d }, accent { 0xffec7811 },
                     headingTop { 0xff0b0b0e }, groupText { 0xffd0d0d0 }, chipText { 0xffc2c2c3 },
                     selectedChip { 0xff1f1f23 }, resultText { 0xffb2b2b2 }, favourite { 0xffff403f },
                     button { 0xff46464a }, thumb { 0xff555555 }, shelf { 0xff202024 }, emptyDot { 0xff202023 },
                     action { 0xff141418 };

        static Palette& current();
    };

    // Colour of a module's dot in the preset list (chooser capture C, converted to sRGB).
    juce::Colour moduleColour (const juce::String& moduleId);
}
