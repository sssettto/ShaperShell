#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace shapershell::ui
{
    // The browser's colours, matching ShaperBox's own (docs/shaperbox-palette.json).
    // Themes (Task 15) replace these.
    struct Palette
    {
        juce::Colour background { 0xff0f0f12 }, panel { 0xff18181c }, bar { 0xff1e1e22 },
                     chip { 0xff2e2e32 }, line { 0xff38383b }, text { 0xfff5f5f5 },
                     textDim { 0xffaeaeb2 }, textFaint { 0xff656568 }, accent { 0xffec7a12 };

        static Palette& current();
    };

    // Colour of a module's dot in the preset list (ShaperBox's module colours, approximate).
    juce::Colour moduleColour (const juce::String& moduleId);
}
