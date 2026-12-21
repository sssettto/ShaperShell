#include <catch2/catch_test_macros.hpp>
#include "core/ShellSettings.h"
#include "TestUtil.h"

using namespace shapershell;

TEST_CASE("settings start with the drawer on the left")
{
    testutil::TempDir dir;
    ShellSettings s (dir.dir.getChildFile ("settings.json"));
    REQUIRE (s.drawerSide() == DrawerSide::Left);
}

TEST_CASE("settings are saved and read back")
{
    testutil::TempDir dir;
    auto f = dir.dir.getChildFile ("settings.json");
    {
        ShellSettings s (f);
        s.setDrawerSide (DrawerSide::Right);
    }
    ShellSettings again (f);
    REQUIRE (again.drawerSide() == DrawerSide::Right);
}

TEST_CASE("a damaged settings file gives the defaults")
{
    testutil::TempDir dir;
    auto f = dir.dir.getChildFile ("settings.json");
    f.replaceWithText ("{ not json");
    ShellSettings s (f);
    REQUIRE (s.drawerSide() == DrawerSide::Left);
    f.replaceWithText ("{\"drawerSide\": \"sideways\"}");
    REQUIRE (ShellSettings (f).drawerSide() == DrawerSide::Left);
}
