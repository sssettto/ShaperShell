#include <catch2/catch_test_macros.hpp>
#include "core/StateInfo.h"
#include "core/StateExtract.h"
#include "TestUtil.h"

using namespace shapershell;

TEST_CASE("visibleModules matches ShaperBox's stored module list for one preset per bank")
{
    for (auto& [rel, g] : testutil::readGolden (testutil::bankFixtures().getChildFile ("golden.csv")))
    {
        INFO (rel.toStdString());
        auto blob = extractState (testutil::bankFixtures().getChildFile ("files").getChildFile (rel));
        REQUIRE (blob.has_value());
        REQUIRE (visibleModules (*blob) == g.modules);
    }
}

TEST_CASE("visibleModules of something that is not a state is empty")
{
    REQUIRE (visibleModules (juce::MemoryBlock ("#zip#\0nope", 10)).isEmpty());
    REQUIRE (visibleModules ({}).isEmpty());
}
