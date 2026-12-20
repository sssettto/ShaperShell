#include <catch2/catch_test_macros.hpp>
#include "core/ShaperBoxLibrary.h"
#include "TestUtil.h"
#include <sqlite3.h>
#include <chrono>

using namespace shapershell;

namespace
{
    void exec (sqlite3* db, const juce::String& sql)
    {
        char* err = nullptr;
        auto rc = sqlite3_exec (db, sql.toRawUTF8(), nullptr, nullptr, &err);
        INFO ((err ? err : "") << " in: " << sql.toStdString());
        sqlite3_free (err);
        REQUIRE (rc == SQLITE_OK);
    }

    // A ShaperBox-shaped library: the real schema plus a handful of rows.
    juce::File makeLibrary (const juce::File& dir)
    {
        juce::File repo (SHAPERSHELL_REPO);
        sqlite3* db = nullptr;
        REQUIRE (sqlite3_open (dir.getChildFile ("presets.db").getFullPathName().toRawUTF8(), &db) == SQLITE_OK);
        exec (db, repo.getChildFile ("scripts/shaperbox/fixtures/schema.sql").loadFileAsString());
        exec (db, R"(
            insert into presets values ('aa11','Pump','',      '0',75,'time,volume');
            insert into presets values ('bb22','Wobble','',    '0',75,'filter');
            insert into presets values ('cc33','Shared','Zed', '0',75,'pan,reverb');
            insert into presets values ('dd44','Mine','',      '0',75,'');
            insert into presets values ('ee55','Bank one','',  '0',75,'time,drive');
            insert into presets values ('ff66','Bank two','',  '0',59,'volume');
            insert into packs values ('Sidechain@Ducking','',''), ('Showcase','',''), ('Banks@GOXAN','','');
            insert into pack_positions values ('bb22','Sidechain@Ducking',1), ('aa11','Sidechain@Ducking',0);
            insert into pack_positions values ('aa11','Showcase',3);
            insert into pack_positions values ('ff66','Banks@GOXAN',1), ('ee55','Banks@GOXAN',0);
        )");
        sqlite3_close (db);
        return dir;
    }

    juce::StringArray names (const juce::Array<SbPreset>& a)
    {
        juce::StringArray n;
        for (auto& p : a) n.add (p.name);
        return n;
    }

    juce::String fileMd5 (const juce::File& f)
    {
        juce::MemoryBlock m;
        f.loadFileAsData (m);
        return testutil::md5 (m);
    }
}

TEST_CASE("ShaperBox's presets are sorted into factory packs, community, mine and banks")
{
    testutil::TempDir t;
    ShaperBoxLibrary lib (makeLibrary (t.dir));
    auto idx = lib.refresh();
    REQUIRE_FALSE (idx.fromCache);

    REQUIRE (idx.factory.size() == 2);
    REQUIRE (names (idx.factory["Sidechain@Ducking"]) == juce::StringArray { "Pump", "Wobble" });   // by position
    REQUIRE (names (idx.factory["Showcase"]) == juce::StringArray { "Pump" });
    REQUIRE (names (idx.community) == juce::StringArray { "Shared" });
    REQUIRE (idx.community[0].author == "Zed");
    REQUIRE (names (idx.mine) == juce::StringArray { "Mine" });
    REQUIRE (idx.banksPacks.size() == 1);
    REQUIRE (names (idx.banksPacks["GOXAN"]) == juce::StringArray { "Bank one", "Bank two" });
}

TEST_CASE("module lists and preset files come from the database")
{
    testutil::TempDir t;
    ShaperBoxLibrary lib (makeLibrary (t.dir));
    auto idx = lib.refresh();
    auto pump = idx.factory["Sidechain@Ducking"][0];
    REQUIRE (pump.hash == "aa11");
    REQUIRE (pump.modules == juce::StringArray { "time", "volume" });
    REQUIRE (pump.datFile == t.dir.getChildFile ("a/a/aa11.dat"));
    REQUIRE (idx.mine[0].modules.isEmpty());
}

TEST_CASE("a locked database gives the last good index, quickly")
{
    testutil::TempDir t;
    ShaperBoxLibrary lib (makeLibrary (t.dir));
    auto first = lib.refresh();
    REQUIRE_FALSE (first.fromCache);

    sqlite3* locker = nullptr;
    REQUIRE (sqlite3_open (t.dir.getChildFile ("presets.db").getFullPathName().toRawUTF8(), &locker) == SQLITE_OK);
    exec (locker, "begin exclusive; insert into presets values ('zz99','New','','0',75,'');");

    auto start = std::chrono::steady_clock::now();
    auto second = lib.refresh();
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds> (std::chrono::steady_clock::now() - start).count();
    exec (locker, "rollback;");
    sqlite3_close (locker);

    REQUIRE (second.fromCache);
    REQUIRE (ms < 1000);
    REQUIRE (names (second.mine) == names (first.mine));
    REQUIRE (second.factory.size() == first.factory.size());
}

TEST_CASE("refreshing never changes ShaperBox's database")
{
    testutil::TempDir t;
    auto dir = makeLibrary (t.dir);
    auto before = fileMd5 (dir.getChildFile ("presets.db"));
    ShaperBoxLibrary lib (dir);
    lib.refresh();
    lib.refresh();
    REQUIRE (fileMd5 (dir.getChildFile ("presets.db")) == before);
}

TEST_CASE("a missing library gives an empty index, without crashing")
{
    testutil::TempDir t;
    ShaperBoxLibrary lib (t.dir.getChildFile ("nope"));
    auto idx = lib.refresh();
    REQUIRE (idx.fromCache);
    REQUIRE (idx.factory.empty());
    REQUIRE (idx.mine.isEmpty());
    REQUIRE_FALSE (t.dir.getChildFile ("nope/presets.db").exists());   // read-only: never created
}

TEST_CASE("the user's real ShaperBox library: 8 banks, 633 bank presets, unchanged", "[real]")
{
    if (juce::SystemStats::getEnvironmentVariable ("SHAPERSHELL_REAL_BANKS", {}).isEmpty())
        SKIP ("set SHAPERSHELL_REAL_BANKS=1 to run");
    auto db = ShaperBoxLibrary::defaultDir().getChildFile ("presets.db");
    auto before = fileMd5 (db);
    ShaperBoxLibrary lib;
    auto idx = lib.refresh();
    REQUIRE_FALSE (idx.fromCache);
    size_t total = 0;
    for (auto& [bank, ps] : idx.banksPacks) total += (size_t) ps.size();
    std::cout << idx.factory.size() << " factory packs, " << idx.community.size() << " community, "
              << idx.mine.size() << " mine, " << idx.banksPacks.size() << " banks / " << total << " presets\n";
    REQUIRE (idx.banksPacks.size() == 8);
    REQUIRE (total == 633);
    REQUIRE (fileMd5 (db) == before);
}
