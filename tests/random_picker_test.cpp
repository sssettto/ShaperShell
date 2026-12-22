#include <catch2/catch_test_macros.hpp>
#include "core/RandomPicker.h"

using namespace shapershell;

namespace
{
    int draw (RandomPicker& picker)
    {
        const int row = picker.choose();
        if (row >= 0) picker.accept (row);
        return row;
    }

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
    rp.setList (list);
    std::vector<int> picks;
    for (int i = 0; i < 1000; ++i)
    {
        auto p = draw (rp);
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
    rp.setList (list);
    int last = -1;
    std::set<int> seen;
    for (int i = 0; i < 200; ++i)
    {
        auto p = draw (rp);
        REQUIRE (p != last);
        last = p;
        seen.insert (p);
    }
    REQUIRE (seen.size() == 5);
}

TEST_CASE("one preset is always picked, none gives -1")
{
    RandomPicker rp (7);
    rp.setList (keys (1));
    REQUIRE (draw (rp) == 0);
    REQUIRE (draw (rp) == 0);
    rp.setList ({});
    REQUIRE (draw (rp) == -1);
}

TEST_CASE("the avoid list follows keys, so a changed search still avoids recent picks")
{
    RandomPicker rp (5);
    auto list = keys (3);
    rp.setList (list);   // p0 p1 p2
    auto first = list[draw (rp)];
    juce::StringArray narrowed { first, "other" };
    rp.setList (narrowed);
    REQUIRE (narrowed[draw (rp)] == "other");
}

TEST_CASE("Random covers every unique preset once per shuffle in a large library")
{
    RandomPicker picker (42);
    picker.setList (keys (8192));
    int last = -1;
    for (int cycle = 0; cycle < 3; ++cycle)
    {
        std::set<int> heard;
        for (int i = 0; i < 8192; ++i)
        {
            const int row = draw (picker);
            REQUIRE (row != last);
            REQUIRE (heard.insert (row).second);
            last = row;
        }
        REQUIRE (heard.size() == 8192);
    }
}

TEST_CASE("Random tracks keys across reordering, duplicate rows and unaccepted loads")
{
    RandomPicker picker (88);
    picker.setList ({ "a", "b", "a" });
    REQUIRE (picker.choose ("a") == 1);
    picker.setList ({ "b", "a", "b" });
    REQUIRE (draw (picker) == 0);
    REQUIRE (draw (picker) == 1);
}

TEST_CASE("Random reshuffles small banks between complete passes")
{
    RandomPicker picker (100);
    picker.setList (keys (5));
    std::set<std::vector<int>> orders;
    for (int cycle = 0; cycle < 10; ++cycle)
    {
        std::vector<int> order;
        for (int i = 0; i < 5; ++i) order.push_back (draw (picker));
        REQUIRE (std::set<int> (order.begin(), order.end()).size() == 5);
        orders.insert (order);
    }
    REQUIRE (orders.size() > 1);
}
