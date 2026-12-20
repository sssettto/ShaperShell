#include <catch2/catch_test_macros.hpp>
#include "core/ShellSettings.h"
#include "TestUtil.h"

using namespace shapershell;

TEST_CASE("settings start with the drawer on the left and the Original theme")
{
    testutil::TempDir dir;
    ShellSettings s (dir.dir.getChildFile ("settings.json"));
    REQUIRE (s.drawerSide() == DrawerSide::Left);
    REQUIRE (s.theme() == "Original");
}

TEST_CASE("settings are saved and read back")
{
    testutil::TempDir dir;
    auto f = dir.dir.getChildFile ("settings.json");
    {
        ShellSettings s (f);
        s.setDrawerSide (DrawerSide::Right);
        s.setTheme ("Light");
    }
    ShellSettings again (f);
    REQUIRE (again.drawerSide() == DrawerSide::Right);
    REQUIRE (again.theme() == "Light");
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
