#include <catch2/catch_test_macros.hpp>
#include "core/Version.h"

TEST_CASE("core links")
{
    REQUIRE(shapershell::coreVersion() == juce::String("0.1.0"));
}
