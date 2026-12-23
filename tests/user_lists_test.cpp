#include <catch2/catch_test_macros.hpp>
#include "core/UserLists.h"
#include "TestUtil.h"

using namespace shapershell;

TEST_CASE("presetKey is the md5 of the state blob")
{
    juce::MemoryBlock b ("#zip#abc", 8);
    REQUIRE (presetKey (b) == testutil::md5 (b));
}

TEST_CASE("recently used keeps the newest 50, newest first")
{
    testutil::TempDir t;
    UserLists lists (t.dir);
    for (int i = 0; i < 60; ++i) lists.noteLoaded ("k" + juce::String (i));
    auto r = lists.recent();
    REQUIRE (r.size() == 50);
    REQUIRE (r[0] == "k59");
    REQUIRE (r[49] == "k10");
}

TEST_CASE("loading an older preset again moves it to the front without a duplicate")
{
    testutil::TempDir t;
    UserLists lists (t.dir);
    lists.noteLoaded ("a"); lists.noteLoaded ("b"); lists.noteLoaded ("c");
    lists.noteLoaded ("a");
    REQUIRE (lists.recent() == juce::StringArray { "a", "c", "b" });
}

TEST_CASE("favourites are kept in the order they were added")
{
    testutil::TempDir t;
    UserLists lists (t.dir);
    lists.setFavourite ("x", true);
    lists.setFavourite ("y", true);
    lists.setFavourite ("x", true);   // no duplicate
    REQUIRE (lists.isFavourite ("x"));
    REQUIRE (lists.favourites() == juce::StringArray { "x", "y" });
    lists.setFavourite ("x", false);
    REQUIRE_FALSE (lists.isFavourite ("x"));
    REQUIRE (lists.favourites() == juce::StringArray { "y" });
}

TEST_CASE("favourites and recents survive reopening")
{
    testutil::TempDir t;
    {
        UserLists lists (t.dir);
        lists.setFavourite ("fav", true);
        lists.noteLoaded ("r1");
        lists.noteLoaded ("r2");
    }
    UserLists again (t.dir);
    REQUIRE (again.favourites() == juce::StringArray { "fav" });
    REQUIRE (again.recent() == juce::StringArray { "r2", "r1" });
}

TEST_CASE("existing drops keys of presets that are gone, keeping order")
{
    REQUIRE (UserLists::existing ({ "a", "gone", "c", "b" }, { "a", "b", "c" }) == juce::StringArray { "a", "c", "b" });
}

TEST_CASE("a damaged list file is treated as empty")
{
    testutil::TempDir t;
    t.dir.getChildFile ("favourites.json").replaceWithText ("{ not json");
    UserLists lists (t.dir);
    REQUIRE (lists.favourites().isEmpty());
    lists.setFavourite ("ok", true);
    REQUIRE (UserLists (t.dir).favourites() == juce::StringArray { "ok" });
}

TEST_CASE ("legacy favourites and recents are rekeyed without losing order")
{
    testutil::TempDir temp;
    UserLists lists (temp.dir);
    lists.setFavourite ("old-a", true);
    lists.setFavourite ("sb:other", true);
    lists.noteLoaded ("old-a");
    lists.noteLoaded ("old-b");
    lists.rekey ({ { "old-a", "bank:one" }, { "old-b", "bank:two" } });
    UserLists reopened (temp.dir);
    REQUIRE (reopened.favourites() == juce::StringArray { "bank:one", "sb:other" });
    REQUIRE (reopened.recent() == juce::StringArray { "bank:two", "bank:one" });
}

TEST_CASE("data lives in Unbox, or in ShaperShell when only the old folder exists")
{
    testutil::TempDir t;
    const auto unbox = t.dir.getChildFile ("Unbox"), old = t.dir.getChildFile ("ShaperShell");
    REQUIRE (UserLists::rootIn (t.dir) == unbox);
    REQUIRE (old.createDirectory());
    REQUIRE (UserLists::rootIn (t.dir) == old);
    REQUIRE (unbox.createDirectory());
    REQUIRE (UserLists::rootIn (t.dir) == unbox);
}
