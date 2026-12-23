#include <catch2/catch_test_macros.hpp>
#include "core/BankLibrary.h"
#include "TestUtil.h"

using namespace shapershell;

namespace
{
    juce::MemoryBlock blob (const char* text) { return juce::MemoryBlock (text, std::strlen (text)); }

    // Tests delete instead of using the real macOS Trash.
    BankLibrary makeLib (const juce::File& root)
    {
        return BankLibrary (root, [] (const juce::File& f) { return f.deleteRecursively(); });
    }
}

TEST_CASE("create, add and list a bank")
{
    testutil::TempDir t;
    auto lib = makeLib (t.dir);
    auto id = lib.createBank ("GOXAN", "/Volumes/USB/GOXAN");
    REQUIRE (lib.addPreset (id, "Wave", blob ("#zip#one"), { "time", "volume" }).isNotEmpty());
    REQUIRE (lib.addPreset (id, "Evil", blob ("#zip#two"), { "filter" }).isNotEmpty());

    auto banks = lib.banks();
    REQUIRE (banks.size() == 1);
    REQUIRE (banks[0].displayName == "GOXAN");
    REQUIRE (banks[0].sourceFolder == "/Volumes/USB/GOXAN");
    REQUIRE (banks[0].count == 2);

    auto ps = lib.presets (id);
    REQUIRE (ps.size() == 2);
    REQUIRE (ps[0].name == "Wave");
    REQUIRE (ps[0].bank == id);
    REQUIRE (ps[0].modules == juce::StringArray { "time", "volume" });
    REQUIRE (ps[0].legacyKey == testutil::md5 (blob ("#zip#one")));
    juce::MemoryBlock stored;
    REQUIRE (ps[1].file.loadFileAsData (stored));
    REQUIRE (stored == blob ("#zip#two"));
}

TEST_CASE("a second bank with the same name gets a number")
{
    testutil::TempDir t;
    auto lib = makeLib (t.dir);
    auto a = lib.createBank ("GOXAN", {});
    auto b = lib.createBank ("GOXAN", {});
    REQUIRE (a != b);
    REQUIRE (lib.banks()[0].displayName == "GOXAN");
    REQUIRE (lib.banks()[1].displayName == "GOXAN 2");
}

TEST_CASE("unsafe and colliding preset names get distinct safe files but keep their names")
{
    testutil::TempDir t;
    auto lib = makeLib (t.dir);
    auto id = lib.createBank ("X", {});
    REQUIRE (lib.addPreset (id, "A/B:C", blob ("#zip#1"), {}).isNotEmpty());
    REQUIRE (lib.addPreset (id, "A/B:C", blob ("#zip#2"), {}).isNotEmpty());
    auto ps = lib.presets (id);
    REQUIRE (ps.size() == 2);
    REQUIRE (ps[0].name == "A/B:C");
    REQUIRE (ps[1].name == "A/B:C");
    REQUIRE (ps[0].file != ps[1].file);
    for (auto& p : ps)
    {
        REQUIRE (p.file.existsAsFile());
        REQUIRE (p.file.getParentDirectory().getParentDirectory() == t.dir);
        REQUIRE_FALSE (p.file.getFileName().containsAnyOf ("/:"));
    }
}

TEST_CASE("names are stored NFC")
{
    testutil::TempDir t;
    auto lib = makeLib (t.dir);
    auto nfd = juce::String (juce::CharPointer_UTF8 ("\xe3\x83\x86\xe3\x82\x99"));   // テ + combining dakuten
    auto nfc = juce::String (juce::CharPointer_UTF8 ("\xe3\x83\x87"));               // デ
    auto id = lib.createBank (nfd, {});
    REQUIRE (lib.addPreset (id, nfd, blob ("#zip#n"), {}).isNotEmpty());
    REQUIRE (lib.banks()[0].displayName == nfc);
    REQUIRE (lib.presets (id)[0].name == nfc);
}

TEST_CASE("rename, reorder and trash banks")
{
    testutil::TempDir t;
    auto lib = makeLib (t.dir);
    auto a = lib.createBank ("A", {});
    auto b = lib.createBank ("B", {});
    auto c = lib.createBank ("C", {});
    REQUIRE (lib.renameBank (b, "Bee"));
    REQUIRE (lib.moveBank (c, 0));
    auto names = [&] { juce::StringArray n; for (auto& x : lib.banks()) n.add (x.displayName); return n; };
    REQUIRE (names() == juce::StringArray { "C", "A", "Bee" });
    auto folder = t.dir.getChildFile (a);
    REQUIRE (folder.isDirectory());
    REQUIRE (lib.trashBank (a));
    REQUIRE (names() == juce::StringArray { "C", "Bee" });
    REQUIRE_FALSE (folder.exists());
}

TEST_CASE("a library reopened on the same folder sees the same data")
{
    testutil::TempDir t;
    juce::String id;
    {
        auto lib = makeLib (t.dir);
        id = lib.createBank ("Keep", "/src");
        REQUIRE (lib.addPreset (id, "P", blob ("#zip#k"), { "time" }).isNotEmpty());
    }
    auto again = makeLib (t.dir);
    REQUIRE (again.banks().size() == 1);
    REQUIRE (again.banks()[0].displayName == "Keep");
    REQUIRE (again.presets (id)[0].name == "P");
    REQUIRE (again.presets (id)[0].modules == juce::StringArray { "time" });
}

TEST_CASE("unknown bank ids are handled without crashing")
{
    testutil::TempDir t;
    auto lib = makeLib (t.dir);
    REQUIRE (lib.presets ("nope").isEmpty());
    REQUIRE_FALSE (lib.addPreset ("nope", "x", blob ("#zip#"), {}).isNotEmpty());
    REQUIRE_FALSE (lib.renameBank ("nope", "y"));
    REQUIRE_FALSE (lib.trashBank ("nope"));
}

TEST_CASE ("replacePreset keeps the id and protects imported banks")
{
    testutil::TempDir temp;
    BankLibrary lib (temp.dir);
    const auto owned = lib.createBank ("Mine", {}, true);
    const auto imported = lib.createBank ("Imported", {});
    const auto first = lib.addPreset (owned, "One", blob ("#zip#old"), {});
    const auto protectedId = lib.addPreset (imported, "One", blob ("#zip#old"), {});
    REQUIRE (lib.replacePreset (owned, first, blob ("#zip#edited"), {}));
    REQUIRE (lib.presets (owned)[0].id == first);
    REQUIRE_FALSE (lib.replacePreset (imported, protectedId, blob ("#zip#edited"), {}));
    REQUIRE (lib.movePreset (owned, first, imported));
    REQUIRE (lib.findPreset (first)->bank == imported);
}

TEST_CASE ("duplicate, rename, reorder and Trash preserve the other preset identities")
{
    testutil::TempDir temp;
    juce::File trashed;
    BankLibrary lib (temp.dir, [&] (const juce::File& file) { trashed = file; return true; });
    const auto bank = lib.createBank ("Mine", {}, true);
    const auto state = blob ("#zip#demo");
    const auto a = lib.addPreset (bank, "A", state, {});
    const auto b = lib.addPreset (bank, "A copy", state, {}, 1);
    REQUIRE (a.isNotEmpty());
    REQUIRE (b.isNotEmpty());
    REQUIRE (a != b);
    REQUIRE_FALSE (lib.renamePreset (bank, b, " "));
    REQUIRE (lib.renamePreset (bank, b, "A"));
    REQUIRE (lib.findPreset (b)->name == "A");
    REQUIRE (lib.findPreset (a)->file != lib.findPreset (b)->file);
    REQUIRE (lib.reorderPreset (bank, b, 0));
    REQUIRE (lib.presets (bank)[0].id == b);
    const auto path = lib.findPreset (b)->file;
    REQUIRE (lib.trashPreset (bank, b));
    REQUIRE (trashed == path);
    REQUIRE_FALSE (lib.findPreset (b).has_value());
    REQUIRE (lib.presets (bank)[0].id == a);
}

TEST_CASE ("a new bank goes last even if the saved order is missing")
{
    testutil::TempDir t;
    BankLibrary lib (t.dir.getChildFile ("lib"));
    lib.createBank ("A", {});
    lib.createBank ("B", {});
    REQUIRE (lib.root().getChildFile ("order.json").deleteFile());
    lib.createBank ("New", {});
    auto banks = lib.banks();
    REQUIRE (banks.size() == 3);
    REQUIRE (banks[0].displayName == "A");
    REQUIRE (banks[2].displayName == "New");
}

TEST_CASE ("a preset whose file is gone can still be removed")
{
    testutil::TempDir t;
    int trashed = 0;
    BankLibrary lib (t.dir.getChildFile ("lib"), [&] (const juce::File&) { ++trashed; return true; });
    const auto bank = lib.createBank ("A", {}, true);
    const auto id = lib.addPreset (bank, "Gone", juce::MemoryBlock ("x", 1), {});
    REQUIRE (lib.findPreset (id)->file.deleteFile());
    REQUIRE (lib.trashPreset (bank, id));
    REQUIRE (lib.presets (bank).isEmpty());
    REQUIRE (trashed == 0);
}
