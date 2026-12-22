#include <catch2/catch_test_macros.hpp>
#include "core/Catalog.h"
#include "core/StateExtract.h"
#include "TestUtil.h"

using namespace shapershell;

namespace
{
    SbPreset sb (const juce::String& hash, const juce::String& name, const juce::String& author = {})
    {
        SbPreset p; p.hash = hash; p.name = name; p.author = author; p.modules = { "time" };
        return p;
    }

    juce::StringArray names (const Catalog& c, const std::vector<int>& idx)
    {
        juce::StringArray n;
        for (auto i : idx) n.add (c.entries[(size_t) i].name);
        return n;
    }
}

TEST_CASE("the catalogue lists ShaperShell banks first, then ShaperBox's sections")
{
    testutil::TempDir t;
    BankLibrary lib (t.dir, [] (const juce::File& f) { return f.deleteRecursively(); });
    auto g = lib.createBank ("GOXAN", {});
    lib.addPreset (g, "Wave", juce::MemoryBlock ("#zip#w", 6), { "time", "volume" });
    lib.addPreset (g, "Evil Wobble", juce::MemoryBlock ("#zip#e", 6), { "filter" });

    SbIndex idx;
    idx.factory["Sidechain@Ducking"] = { sb ("a1", "Pump") };
    idx.factory["Sidechain@Triggered"] = { sb ("a2", "Kick Duck") };
    idx.factory["Showcase"] = { sb ("a3", "Big Wobble") };
    idx.community = { sb ("c1", "Shared wobble", "Zed") };
    idx.mine = { sb ("m1", "test") };
    idx.banksPacks["GOXAN"] = { sb ("b1", "Wave [GOXAN]") };   // migrated copy: not listed

    auto c = buildCatalog (lib, idx);
    REQUIRE (c.banks.size() == 1);
    REQUIRE (c.banks[0].label == "GOXAN");
    REQUIRE (names (c, c.banks[0].entries) == juce::StringArray { "Wave", "Evil Wobble" });

    REQUIRE (c.categories.size() == 2);
    REQUIRE (c.categories[0].label == "Showcase");      // Showcase first, then A–Z
    REQUIRE (c.categories[1].label == "Sidechain");
    REQUIRE (c.categories[1].subs.size() == 2);
    REQUIRE (names (c, c.categories[1].all.entries) == juce::StringArray { "Pump", "Kick Duck" });
    REQUIRE (names (c, c.community.entries) == juce::StringArray { "Shared wobble" });
    REQUIRE (names (c, c.mine.entries) == juce::StringArray { "test" });
    REQUIRE (c.entries.size() == 7);   // Banks@ copies excluded

    auto& wave = c.entries[(size_t) c.banks[0].entries[0]];
    REQUIRE (wave.key == "bank:" + wave.presetId);
    REQUIRE (wave.origin == "GOXAN");
    REQUIRE (wave.modules == juce::StringArray { "time", "volume" });
    REQUIRE (c.indexOfKey (wave.key) == c.banks[0].entries[0]);
    REQUIRE (c.entries[(size_t) c.mine.entries[0]].key == "sb:m1");
}

TEST_CASE("search finds presets by name across every section, ignoring case")
{
    testutil::TempDir t;
    BankLibrary lib (t.dir, [] (const juce::File& f) { return f.deleteRecursively(); });
    auto g = lib.createBank ("GOXAN", {});
    lib.addPreset (g, "Evil Wobble", juce::MemoryBlock ("#zip#e", 6), {});
    SbIndex idx;
    idx.factory["Showcase"] = { sb ("a3", "Big WOBBLE") };
    idx.community = { sb ("c1", "shared wobble", "Zed"), sb ("c2", "Pump") };
    auto c = buildCatalog (lib, idx);
    REQUIRE (names (c, c.search ("wobble")) == juce::StringArray { "Evil Wobble", "Big WOBBLE", "shared wobble" });
    REQUIRE (c.search ("  ").size() == c.entries.size());
    REQUIRE (c.search ("nothing like this").empty());
}

TEST_CASE ("legacy project ids resolve to the same stable preset after a move")
{
    testutil::TempDir temp;
    BankLibrary lib (temp.dir);
    const auto from = lib.createBank ("From", {});
    const auto to = lib.createBank ("To", {}, true);
    const auto state = temp.dir.getChildFile (from).getChildFile ("Wave.sbstate");
    REQUIRE (state.replaceWithData ("#zip#w", 6));
    const auto metadata = state.getSiblingFile ("bank.json");
    REQUIRE (metadata.replaceWithText (R"({"displayName":"From","presets":[{"name":"Wave","file":"Wave.sbstate","key":"legacy-hash"}]})"));
    const auto legacy = "bank:" + from + "/Wave.sbstate";
    const auto migration = lib.ensureIds();
    REQUIRE (migration.at ("legacy-hash") == migration.at (legacy));
    REQUIRE (lib.ensureIds().empty());
    const auto id = lib.presets (from)[0].id;
    REQUIRE (lib.movePreset (from, id, to));
    REQUIRE (lib.addPreset (from, "Wave", juce::MemoryBlock ("#zip#w", 6), {}).isNotEmpty());
    const auto catalog = buildCatalog (lib, {});
    const auto index = catalog.indexOfId ("bank:" + id);
    REQUIRE (index >= 0);
    REQUIRE (catalog.indexOfId (legacy) == index);
    REQUIRE (catalog.entries[(size_t) index].editable);
}
