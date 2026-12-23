#include <catch2/catch_test_macros.hpp>
#include "core/ChainName.h"
#include <set>

using namespace shapershell;

TEST_CASE ("chain name words are unique, short and plainly spelled")
{
    for (auto* words : { &chainAdjectives(), &chainNouns() })
    {
        REQUIRE (words->size() >= 90);
        std::set<juce::String> seen;
        for (const auto& w : *words)
        {
            INFO (w);
            REQUIRE (seen.insert (w).second);
            REQUIRE (w.length() <= 9);
            REQUIRE (w.containsOnly ("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ"));
            REQUIRE (w == w.substring (0, 1).toUpperCase() + w.substring (1).toLowerCase());
        }
    }
}

TEST_CASE ("no word can be paired with itself")
{
    for (const auto& w : chainAdjectives())
    {
        INFO (w);
        REQUIRE_FALSE (chainNouns().contains (w));
    }
}

TEST_CASE ("chain names are two words and never one already in use")
{
    juce::Random rng (5);
    std::set<juce::String> used;
    for (int i = 0; i < 3000; ++i)
    {
        const auto name = makeChainName (rng, [&] (const juce::String& n) { return used.count (n) > 0; });
        REQUIRE (juce::StringArray::fromTokens (name, false).size() == 2);
        REQUIRE_FALSE (name.containsChar ('-'));
        REQUIRE (used.insert (name).second);
    }
    REQUIRE (makeChainName (rng, [] (const juce::String& n) { return ! n.endsWith (" 3"); }).endsWith (" 3"));
}
