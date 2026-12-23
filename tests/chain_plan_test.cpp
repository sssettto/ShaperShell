#include <catch2/catch_test_macros.hpp>
#include "core/ChainPlan.h"
#include "core/StateInfo.h"
#include "TestUtil.h"
#include <set>

using namespace shapershell;

namespace
{
    Catalog library (std::vector<juce::StringArray> presets)
    {
        Catalog c;
        for (auto& modules : presets)
        {
            CatalogEntry e;
            e.modules = modules;
            c.entries.push_back (e);
        }
        return c;
    }
}

TEST_CASE ("a random chain has 2-6 different modules, each from a listed preset that uses it")
{
    auto c = library ({ { "time", "volume" }, { "pitch", "compressor" }, { "reverb", "crush", "pan" }, { "width" } });
    juce::Random rng (7);
    std::set<size_t> sizes;
    std::set<juce::String> first;
    for (int n = 0; n < 500; ++n)
    {
        auto plan = planChain (c, { 0, 1, 2 }, {}, Wildness::Chaotic, rng);   // preset 3 isn't in the list
        sizes.insert (plan.size);
        REQUIRE (plan.slots.size() == 7);   // the spares are there too
        std::set<juce::String> modules;
        for (auto& slot : plan.slots)
        {
            REQUIRE (modules.insert (slot.module).second);
            REQUIRE_FALSE (slot.candidates.empty());
            REQUIRE (std::set<int> (slot.candidates.begin(), slot.candidates.end()).size() == slot.candidates.size());
            for (int i : slot.candidates)
            {
                REQUIRE (i != 3);
                REQUIRE (c.entries[(size_t) i].modules.contains (slot.module == "dynamics" ? "compressor" : slot.module));
            }
        }
        first.insert (plan.slots.front().module);
    }
    REQUIRE (sizes == std::set<size_t> { 2, 3, 4, 5, 6 });
    REQUIRE (first.size() == 7);   // any module can lead
}

TEST_CASE ("a module only one preset uses comes up about as often as a common one")
{
    std::vector<juce::StringArray> presets (200, juce::StringArray { "volume", "time", "filter", "pan", "drive", "crush" });
    presets.push_back ({ "pitch" });
    auto c = library (presets);
    std::vector<int> all;
    for (int i = 0; i < (int) presets.size(); ++i) all.push_back (i);
    juce::Random rng (3);
    int pitch = 0, volume = 0;
    for (int n = 0; n < 2000; ++n)
    {
        const auto plan = planChain (c, all, {}, Wildness::Chaotic, rng);
        for (size_t i = 0; i < plan.size; ++i)
        {
            pitch += plan.slots[i].module == "pitch";
            volume += plan.slots[i].module == "volume";
        }
    }
    REQUIRE (std::abs (pitch - volume) < 200);
}

TEST_CASE ("no chain without two sound-shaping modules to combine")
{
    juce::Random rng (1);
    REQUIRE (planChain (library ({}), {}, {}, Wildness::Chaotic, rng).slots.empty());
    REQUIRE (planChain (library ({ { "volume" }, { "volume", "oscilloscope" }, { "empty" } }), { 0, 1, 2 }, {}, Wildness::Chaotic, rng).slots.empty());
    REQUIRE (planChain (library ({ { "volume" }, { "time" } }), { 0, 1 }, {}, Wildness::Chaotic, rng).size == 2);
}

// ShaperBox keeps "user waves" in nine slots on the preset, not in the module. A shape linked to a
// slot reloads from it, so in a chain (whose slots are blank) it would lose every point.
TEST_CASE ("a shape linked to a user wave slot keeps its points in a chain")
{
    juce::MemoryBlock fixture;
    REQUIRE (testutil::fixtures().getChildFile ("state.dat").loadFileAsData (fixture));
    auto donor = testutil::decodeBlob (fixture);
    int linked = 0;
    std::function<void (juce::ValueTree, bool)> visit = [&] (juce::ValueTree node, bool link)
    {
        if (node["id"].toString() == "selectedWaveButton")
        {
            auto group = node.getChildWithProperty ("id", "group");
            if (link) group.setProperty ("value", 0, nullptr);
            linked += (int) group["value"] == 0;
        }
        for (auto child : node) visit (child, link);
    };
    visit (donor.getChildWithProperty ("id", "volume"), true);
    REQUIRE (linked > 0);
    juce::MemoryOutputStream out;
    out.write ("#zip#\0", 6);
    {
        juce::GZIPCompressorOutputStream compressed (out);
        donor.writeToStream (compressed);
    }
    const auto chain = assembleChain (fixture, { { "volume", "A", out.getMemoryBlock() } });
    REQUIRE_FALSE (chain.isEmpty());
    linked = 0;
    visit (testutil::decodeBlob (chain).getChildWithProperty ("id", "volume"), false);
    REQUIRE (linked == 0);
}

TEST_CASE ("a rare enabled donor can be found beyond the first eight candidates")
{
    auto c = library (std::vector<juce::StringArray> (20, { "pitch", "time" }));
    juce::Random rng (1);
    std::vector<int> rows;
    for (int i = 0; i < 20; ++i) rows.push_back (i);
    auto plan = planChain (c, rows, {}, Wildness::Balanced, rng);
    REQUIRE (plan.slots.size() == 2);
    for (auto& slot : plan.slots)
    {
        std::sort (slot.candidates.begin(), slot.candidates.end());
        REQUIRE (slot.candidates == rows);
    }
}
