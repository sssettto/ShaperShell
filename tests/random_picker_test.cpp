#include <catch2/catch_test_macros.hpp>
#include "core/RandomPicker.h"

using namespace shapershell;

namespace
{
    juce::StringArray keys (int n)
    {
        juce::StringArray k;
        for (int i = 0; i < n; ++i) k.add ("p" + juce::String (i));
        return k;
    }
}

TEST_CASE("with 30 presets, no preset repeats within 10 picks")
{
    RandomPicker rp (1234);
    auto list = keys (30);
    std::vector<int> picks;
    for (int i = 0; i < 1000; ++i)
    {
        auto p = rp.pick (list);
        REQUIRE (p >= 0);
        REQUIRE (p < 30);
        picks.push_back (p);
    }
    for (size_t i = 0; i < picks.size(); ++i)
        for (size_t j = i + 1; j < std::min (picks.size(), i + 10); ++j)
            REQUIRE (picks[i] != picks[j]);
}

TEST_CASE("with 5 presets, never the same twice in a row, and all get picked")
{
    RandomPicker rp (99);
    auto list = keys (5);
    int last = -1;
    std::set<int> seen;
    for (int i = 0; i < 200; ++i)
    {
        auto p = rp.pick (list);
        REQUIRE (p != last);
        last = p;
        seen.insert (p);
    }
    REQUIRE (seen.size() == 5);
}

TEST_CASE("one preset is always picked, none gives -1")
{
    RandomPicker rp (7);
    REQUIRE (rp.pick (keys (1)) == 0);
    REQUIRE (rp.pick (keys (1)) == 0);
    REQUIRE (rp.pick ({}) == -1);
}

TEST_CASE("the avoid list follows keys, so a changed search still avoids recent picks")
{
    RandomPicker rp (5);
    auto list = keys (3);   // p0 p1 p2
    auto first = list[rp.pick (list)];
    juce::StringArray narrowed { first, "other" };
    REQUIRE (narrowed[rp.pick (narrowed)] == "other");
}
