#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace shapershell::ui::type
{
    // Point heights are em sizes. JUCE's default height includes ascent and descent.
    inline juce::Font face (float points, int style = juce::Font::plain)
    {
        return juce::Font (juce::FontOptions ("Verdana", points, style).withPointHeight (points));
    }

    inline juce::Font group()   { return face (11, juce::Font::bold).withHorizontalScale (0.97f); }
    inline juce::Font chip()    { return face (12).withHorizontalScale (0.96f); }
    inline juce::Font result()  { return face (13.0f).withHorizontalScale (0.99f); }
    inline juce::Font caption() { return face (11.5f); }
    inline juce::Font control() { return face (11.5f); }
}
