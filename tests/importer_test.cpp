#include <catch2/catch_test_macros.hpp>
#include "core/Importer.h"
#include "core/StateExtract.h"
#include "core/StateInfo.h"
#include "TestUtil.h"

using namespace shapershell;

namespace
{
    juce::File fixtureFile (const char* name) { return testutil::bankFixtures().getChildFile ("files").getChildFile (name); }

    // A bank folder the way packs ship: nested folders, Mac junk, extras, and one exact copy.
    juce::File makeSource (const juce::File& dir)
    {
        auto src = dir.getChildFile ("! ## GOXAN SH3 Bank");
        auto sub = src.getChildFile ("Presets/Deep");
        sub.createDirectory();
        fixtureFile ("GOXAN-#DEEPINURMOM.fst").copyFileTo (src.getChildFile ("Presets/#DEEPINURMOM.fst"));
        fixtureFile ("EUROPE-BEWiTHMEBABE+++++.fst").copyFileTo (sub.getChildFile ("bewithme.fst"));
        fixtureFile ("BIOSPHERE-AUREA (jasper).fxp").copyFileTo (sub.getChildFile ("aurea.FXP"));
        fixtureFile ("GOXAN-#DEEPINURMOM.fst").copyFileTo (sub.getChildFile ("copy of deep.fst"));    // duplicate
        src.getChildFile ("._#DEEPINURMOM.fst").replaceWithText ("mac resource fork");
        src.getChildFile (".DS_Store").replaceWithText ("x");
        src.getChildFile ("Readme.pdf").replaceWithText ("%PDF");
        src.getChildFile ("Follow me.url").replaceWithText ("[InternetShortcut]");
        return src;
    }

    std::map<juce::String, juce::String> snapshot (const juce::File& dir)
    {
        std::map<juce::String, juce::String> out;
        for (auto& f : dir.findChildFiles (juce::File::findFiles, true, "*", juce::File::FollowSymlinks::no))
        {
            juce::MemoryBlock m;
            f.loadFileAsData (m);
            out[f.getRelativePathFrom (dir)] = testutil::md5 (m);
        }
        return out;
    }

    BankLibrary makeLib (const juce::File& root)
    {
        return BankLibrary (root, [] (const juce::File& f) { return f.deleteRecursively(); });
    }
}

TEST_CASE("importing a pack folder finds nested presets, skips junk, reports extras and duplicates")
{
    testutil::TempDir t;
    auto src = makeSource (t.dir.getChildFile ("usb"));
    auto lib = makeLib (t.dir.getChildFile ("lib"));

    auto r = importFolder (src, "GOXAN", lib);
    REQUIRE (r.imported == 3);
    REQUIRE (r.duplicates.size() == 1);
    REQUIRE (r.duplicates[0].contains ("copy of deep.fst"));
    juce::StringArray notImported = r.notImported;
    notImported.sort (true);
    REQUIRE (notImported.size() == 2);
    REQUIRE (notImported[0].endsWith ("Follow me.url"));
    REQUIRE (notImported[1].endsWith ("Readme.pdf"));

    auto banks = lib.banks();
    REQUIRE (banks.size() == 1);
    REQUIRE (banks[0].id == r.bankId);
    REQUIRE (banks[0].displayName == "GOXAN");
    REQUIRE (banks[0].sourceFolder == src.getFullPathName());

    juce::StringArray names;
    for (auto& p : lib.presets (r.bankId)) names.add (p.name);
    REQUIRE (names == juce::StringArray { "#DEEPINURMOM", "aurea", "bewithme" });   // A–Z, ignoring case
}

TEST_CASE("importing reports progress from start to finish, never backwards")
{
    testutil::TempDir t;
    auto src = makeSource (t.dir.getChildFile ("usb"));
    auto lib = makeLib (t.dir.getChildFile ("lib"));
    std::vector<float> seen;
    importFolder (src, "GOXAN", lib, [&] (float p) { seen.push_back (p); });
    REQUIRE (seen.size() > 4);
    REQUIRE (seen.front() >= 0.0f);
    REQUIRE (std::is_sorted (seen.begin(), seen.end()));
    REQUIRE (seen.back() == 1.0f);
}

TEST_CASE("imported presets hold exactly the extracted state and its modules")
{
    testutil::TempDir t;
    auto src = makeSource (t.dir.getChildFile ("usb"));
    auto lib = makeLib (t.dir.getChildFile ("lib"));
    auto r = importFolder (src, "GOXAN", lib);
    for (auto& p : lib.presets (r.bankId))
    {
        juce::MemoryBlock stored;
        REQUIRE (p.file.loadFileAsData (stored));
        REQUIRE (stored.getSize() > 6);
        REQUIRE (std::memcmp (stored.getData(), "#zip#\0", 6) == 0);
        REQUIRE (p.legacyKey == testutil::md5 (stored));
        REQUIRE_FALSE (p.modules.isEmpty());
        REQUIRE (p.modules == visibleModules (stored));
        if (p.modules.contains ("time")) REQUIRE (p.modules[0] == "time");
    }
}

TEST_CASE("the source folder is left byte-for-byte unchanged")
{
    testutil::TempDir t;
    auto src = makeSource (t.dir.getChildFile ("usb"));
    auto before = snapshot (src);
    auto lib = makeLib (t.dir.getChildFile ("lib"));
    importFolder (src, "GOXAN", lib);
    REQUIRE (snapshot (src) == before);
}

TEST_CASE("a preset that is also in another bank is still imported")
{
    testutil::TempDir t;
    auto src = makeSource (t.dir.getChildFile ("usb"));
    auto lib = makeLib (t.dir.getChildFile ("lib"));
    auto other = lib.createBank ("Other", {});
    auto blob = extractState (fixtureFile ("GOXAN-#DEEPINURMOM.fst"));
    REQUIRE (lib.addPreset (other, "Deep", *blob, { "time" }).isNotEmpty());
    auto r = importFolder (src, "GOXAN", lib);
    REQUIRE (r.imported == 3);
    REQUIRE (r.duplicates.size() == 1);
}

TEST_CASE("importing the same folder twice makes two banks")
{
    testutil::TempDir t;
    auto src = makeSource (t.dir.getChildFile ("usb"));
    auto lib = makeLib (t.dir.getChildFile ("lib"));
    importFolder (src, "GOXAN", lib);
    importFolder (src, "GOXAN", lib);
    auto banks = lib.banks();
    REQUIRE (banks.size() == 2);
    REQUIRE (banks[0].displayName == "GOXAN");
    REQUIRE (banks[1].displayName == "GOXAN 2");
}

TEST_CASE("a preset file with no ShaperBox state is reported, not imported")
{
    testutil::TempDir t;
    auto src = t.dir.getChildFile ("src");
    src.createDirectory();
    src.getChildFile ("broken.fst").replaceWithText ("not a preset");
    fixtureFile ("MUSIQUE-4EVER [Strella].fst").copyFileTo (src.getChildFile ("4EVER [Strella].fst"));
    auto lib = makeLib (t.dir.getChildFile ("lib"));
    auto r = importFolder (src, "M", lib);
    REQUIRE (r.imported == 1);
    REQUIRE (r.notImported.size() == 1);
    REQUIRE (r.notImported[0].endsWith ("broken.fst"));
}

TEST_CASE ("a folder without presets doesn't leave an empty bank behind")
{
    testutil::TempDir t;
    auto src = t.dir.getChildFile ("Documents");
    REQUIRE (src.createDirectory().wasOk());
    REQUIRE (src.getChildFile ("Notes.txt").replaceWithText ("hello"));
    auto lib = makeLib (t.dir.getChildFile ("lib"));
    auto r = importFolder (src, "Documents", lib);
    REQUIRE (r.imported == 0);
    REQUIRE (r.notImported.size() == 1);
    REQUIRE (r.bankId.isEmpty());
    REQUIRE (lib.banks().isEmpty());
}
