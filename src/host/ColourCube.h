#pragma once
#include <juce_graphics/juce_graphics.h>

namespace shapershell::host
{
    // CIColorCube data: size^3 RGBA float entries, red varying fastest, then green, then blue.
    juce::MemoryBlock identityCube (int size);
    juce::MemoryBlock hueRotationCube (int size, float degrees);   // test cube for the theming check
}
