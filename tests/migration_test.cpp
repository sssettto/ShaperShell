#include <catch2/catch_test_macros.hpp>
#include "core/Migration.h"
#include "core/StateExtract.h"
#include "TestUtil.h"

using namespace shapershell;

namespace
{
    SbPreset sbPreset (const juce::File& dir, const juce::String& hash, const juce::String& name, const juce::File& from)
    {
        SbPreset p;
        p.hash = hash;
        p.name = name;
        p.modules = { "time" };
        p.datFile = dir.getChildFile (hash + ".dat");
        auto blob = *extractState (from);
        p.datFile.replaceWithData (blob.getData(), blob.getSize());
        return p;
    }

    BankLibrary makeLib (const juce::File& root)
    {
        return BankLibrary (root, [] (const juce::File& f) { return f.deleteRecursively(); });
    }
}

TEST_CASE("ShaperBox's BANKS packs become ShaperShell banks once")
{
    testutil::TempDir t;
    auto files = testutil::bankFixtures().getChildFile ("files");
    SbIndex idx;
    idx.banksPacks["GOXAN"] = { sbPreset (t.dir, "h1", "#DEEPINURMOM [GOXAN]", files.getChildFile ("GOXAN-#DEEPINURMOM.fst")),
                                sbPreset (t.dir, "h2", "AUREA [goxan]", files.getChildFile ("BIOSPHERE-AUREA (jasper).fxp")) };
    idx.banksPacks["Life's Good"] = { sbPreset (t.dir, "h3", "LGT - 2SILENT [Life's Good]", files.getChildFile ("LifesGood-LGT - 2SILENT.fst")) };
    SbPreset missing;
    missing.hash = "gone"; missing.name = "Gone [Life's Good]"; missing.datFile = t.dir.getChildFile ("gone.dat");
    idx.banksPacks["Life's Good"].add (missing);

    auto lib = makeLib (t.dir.getChildFile ("lib"));
    REQUIRE (migrateBanksPacks (idx, lib) == 3);

    auto banks = lib.banks();
    REQUIRE (banks.size() == 2);
    REQUIRE (banks[0].displayName == "GOXAN");
    REQUIRE (banks[1].displayName == "Life's Good");
    juce::StringArray names;
    for (auto& p : lib.presets (banks[0].id)) names.add (p.name);
    REQUIRE (names == juce::StringArray { "#DEEPINURMOM", "AUREA" });   // position order, tag stripped
    REQUIRE (lib.presets (banks[1].id)[0].name == "LGT - 2SILENT");
    REQUIRE (lib.presets (banks[0].id)[0].modules == juce::StringArray { "time" });

    REQUIRE (lib.root().getChildFile (".migrated").existsAsFile());
    REQUIRE (migrateBanksPacks (idx, lib) == 0);
    REQUIRE (lib.banks().size() == 2);
}

TEST_CASE("with no BANKS packs, migration marks itself done and does nothing")
{
    testutil::TempDir t;
    auto lib = makeLib (t.dir);
    REQUIRE (migrateBanksPacks (SbIndex {}, lib) == 0);
    REQUIRE (lib.banks().isEmpty());
    REQUIRE (lib.root().getChildFile (".migrated").existsAsFile());
}
