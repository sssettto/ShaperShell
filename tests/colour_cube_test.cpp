#include <catch2/catch_test_macros.hpp>
#include "host/ColourCube.h"

using namespace shapershell::host;

static juce::Colour at (const juce::MemoryBlock& cube, int size, int r, int g, int b)
{
    auto* f = static_cast<const float*> (cube.getData());
    auto i = ((size_t) b * (size_t) size * (size_t) size + (size_t) g * (size_t) size + (size_t) r) * 4;
    return juce::Colour::fromFloatRGBA (f[i], f[i + 1], f[i + 2], f[i + 3]);
}

TEST_CASE("identity cube maps every lattice colour to itself")
{
    auto cube = identityCube (8);
    REQUIRE (cube.getSize() == (size_t) 8 * 8 * 8 * 4 * sizeof (float));
    REQUIRE (at (cube, 8, 7, 0, 0) == juce::Colour (255, 0, 0));
    REQUIRE (at (cube, 8, 0, 7, 0) == juce::Colour (0, 255, 0));
    REQUIRE (at (cube, 8, 0, 0, 7) == juce::Colour (0, 0, 255));
}

TEST_CASE("hue-rotation test cube turns red into cyan and keeps greys")
{
    auto cube = hueRotationCube (8, 180.0f);
    auto red = at (cube, 8, 7, 0, 0);
    REQUIRE (red.getRed() < 5);
    REQUIRE (red.getGreen() > 250);
    REQUIRE (red.getBlue() > 250);
    auto grey = at (cube, 8, 3, 3, 3);
    REQUIRE (std::abs ((int) grey.getRed() - (int) grey.getGreen()) < 2);
    REQUIRE (std::abs ((int) grey.getGreen() - (int) grey.getBlue()) < 2);
}
