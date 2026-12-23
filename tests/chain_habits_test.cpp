#include <catch2/catch_test_macros.hpp>
#include "core/ChainHabits.h"
#include "TestUtil.h"

using namespace shapershell;

namespace
{
    // Mostly time > filter > pan, sometimes with volume; crush only ever with noise.
    ChainHabits example()
    {
        ChainHabits h;
        for (int i = 0; i < 60; ++i) h.learn ({ "time", "filter", "pan" });
        for (int i = 0; i < 20; ++i) h.learn ({ "time", "filter", "volume", "pan" });
        for (int i = 0; i < 20; ++i) h.learn ({ "crush", "noise" });
        return h;
    }
    const juce::StringArray all { "crush", "filter", "noise", "pan", "time", "volume" };

    int percent (Wildness w, std::function<bool (juce::Random&)> test)
    {
        juce::Random rng (42 + (int) w);
        int hits = 0;
        for (int i = 0; i < 4000; ++i) hits += test (rng);
        return hits / 40;
    }
}

TEST_CASE ("orders follow the banks when safe and lose the habit as wildness rises")
{
    const auto h = example();
    int last = 101;
    for (auto w : { Wildness::Safe, Wildness::Balanced, Wildness::Wild, Wildness::Chaotic })
    {
        const int usual = percent (w, [&] (juce::Random& r) { return h.order ({ "pan", "filter", "time" }, w, r).joinIntoString (">") == "time>filter>pan"; });
        INFO (usual);
        REQUIRE (usual < last);
        last = usual;
        if (w == Wildness::Safe) REQUIRE (usual > 95);
        if (w == Wildness::Chaotic) { REQUIRE (usual > 13); REQUIRE (usual < 21); }   // one of six orders
    }
}

TEST_CASE ("modules the banks combine are picked together")
{
    const auto h = example();
    // Of the pairs that include this module, how many have noise as the other one?
    auto withNoise = [&] (const juce::String& module, Wildness w)
    {
        int picked = 0, both = 0;
        percent (w, [&] (juce::Random& r)
        {
            auto two = h.pickModules (all, 2, w, r);
            two.removeRange (2, two.size());
            picked += two.contains (module);
            both += two.contains (module) && two.contains ("noise");
            return true;
        });
        return 100 * both / juce::jmax (1, picked);
    };
    REQUIRE (withNoise ("crush", Wildness::Balanced) > 3 * withNoise ("filter", Wildness::Balanced));
    REQUIRE (std::abs (withNoise ("crush", Wildness::Chaotic) - withNoise ("filter", Wildness::Chaotic)) < 6);
}

TEST_CASE ("chaotic treats every module and length alike")
{
    const auto h = example();
    for (const auto& m : all)
    {
        const int p = percent (Wildness::Chaotic, [&] (juce::Random& r) { return h.pickModules (all, 3, Wildness::Chaotic, r)[0] == m; });
        INFO (m << " " << p);
        REQUIRE (p > 13); REQUIRE (p < 21);
    }
    for (int n = ChainHabits::kShortest; n <= ChainHabits::kLongest; ++n)
    {
        const int p = percent (Wildness::Chaotic, [&] (juce::Random& r) { return h.pickLength (Wildness::Chaotic, r) == n; });
        REQUIRE (p > 16); REQUIRE (p < 24);
    }
}

TEST_CASE ("picking keeps every module exactly once, with or without anything learned")
{
    juce::Random rng (9);
    for (const auto& h : { ChainHabits(), example() })
        for (int w = 0; w < wildnessNames().size(); ++w)
            for (int i = 0; i < 200; ++i)
            {
                auto picked = h.pickModules (all, 4, (Wildness) w, rng);
                auto ordered = h.order (picked, (Wildness) w, rng);
                picked.sort (false);
                ordered.sort (false);
                REQUIRE (picked == all);
                REQUIRE (ordered == all);
            }
}

TEST_CASE ("the chain cache rereads only presets that changed")
{
    testutil::TempDir temp;
    const auto json = temp.dir.getChildFile ("chain-cache.json"), preset = temp.dir.getChildFile ("a.sbstate");
    REQUIRE (testutil::fixtures().getChildFile ("state.dat").copyFileTo (preset));
    juce::StringArray modules;
    {
        ChainCache cache (json);
        modules = cache.modulesOf (preset);
        REQUIRE_FALSE (modules.isEmpty());
        cache.save();
    }
    // Same date, unreadable contents: the answer can only come from the cache.
    const auto date = preset.getLastModificationTime();
    REQUIRE (preset.replaceWithText ("not a preset"));
    REQUIRE (preset.setLastModificationTime (date));
    REQUIRE (ChainCache (json).modulesOf (preset) == modules);
    REQUIRE (preset.setLastModificationTime (date + juce::RelativeTime::minutes (1)));
    REQUIRE (ChainCache (json).modulesOf (preset).isEmpty());
    REQUIRE (json.replaceWithText ("{ damaged"));
    REQUIRE (ChainCache (json).modulesOf (preset).isEmpty());
}

TEST_CASE ("parallel chain caches preserve progress from other instances")
{
    testutil::TempDir temp;
    auto json = temp.dir.getChildFile ("chain-cache.json");
    ChainCache first (json), second (json);
    for (auto name : { "A", "B" })
    {
        auto file = temp.dir.getChildFile (name);
        REQUIRE (testutil::fixtures().getChildFile ("state.dat").copyFileTo (file));
        REQUIRE_FALSE ((file.getFileName() == "A" ? first : second).modulesOf (file).isEmpty());
    }
    first.save();
    second.save();
    auto saved = juce::JSON::parse (json);
    REQUIRE (saved.isObject());
    REQUIRE (saved.getDynamicObject()->getProperties().size() == 2);
}
