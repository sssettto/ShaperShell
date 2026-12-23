#include <catch2/catch_test_macros.hpp>
#include "core/ShellSettings.h"
#include "TestUtil.h"

using namespace shapershell;

TEST_CASE("settings start with the drawer on the right")
{
    testutil::TempDir dir;
    ShellSettings s (dir.dir.getChildFile ("settings.json"));
    REQUIRE (s.drawerSide() == DrawerSide::Right);
}

TEST_CASE("settings are saved and read back")
{
    testutil::TempDir dir;
    auto f = dir.dir.getChildFile ("settings.json");
    {
        ShellSettings s (f);
        s.setDrawerSide (DrawerSide::Left);
    }
    ShellSettings again (f);
    REQUIRE (again.drawerSide() == DrawerSide::Left);
}

TEST_CASE("a damaged settings file gives the defaults")
{
    testutil::TempDir dir;
    auto f = dir.dir.getChildFile ("settings.json");
    f.replaceWithText ("{ not json");
    ShellSettings s (f);
    REQUIRE (s.drawerSide() == DrawerSide::Right);
    f.replaceWithText ("{\"drawerSide\": \"sideways\"}");
    REQUIRE (ShellSettings (f).drawerSide() == DrawerSide::Right);
}

TEST_CASE ("two instances don't undo each other's settings")
{
    testutil::TempDir temp;
    const auto file = temp.dir.getChildFile ("settings.json");
    ShellSettings a (file), b (file);
    a.setChainBanks ({ "one", "two" });
    b.setDrawerSide (DrawerSide::Left);
    a.setChainWildness (Wildness::Wild);
    ShellSettings c (file);
    REQUIRE (c.chainWildness() == Wildness::Wild);
    REQUIRE (c.chainBanks() == juce::StringArray ({ "one", "two" }));
    REQUIRE (c.drawerSide() == DrawerSide::Left);
}
