#include <catch2/catch_test_macros.hpp>
#include "core/Theme.h"
#include "core/ShellSettings.h"
#include "TestUtil.h"

using namespace shapershell;

namespace
{
    constexpr float kTol = 1.0f / 255.0f;

    struct Rgb { float r, g, b; };
    Rgb rgbOf (juce::Colour c) { return { c.getFloatRed(), c.getFloatGreen(), c.getFloatBlue() }; }
    Rgb mix (Rgb a, Rgb b, float t) { return { a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t }; }
    float dist (Rgb a, Rgb b) { return std::sqrt ((a.r - b.r) * (a.r - b.r) + (a.g - b.g) * (a.g - b.g) + (a.b - b.b) * (a.b - b.b)); }
    bool near (Rgb a, Rgb b, float tol)
    {
        return std::abs (a.r - b.r) <= tol && std::abs (a.g - b.g) <= tol && std::abs (a.b - b.b) <= tol;
    }
    Rgb mapped (const Theme& t, Rgb c)
    {
        ThemeMapper m (t);
        float v[3] = { c.r, c.g, c.b };
        m.map (v);
        return { v[0], v[1], v[2] };
    }
    Theme originalWith (std::initializer_list<std::pair<const char*, juce::uint32>> changes)
    {
        Theme t = builtinThemes()[0];
        t.name = "Test";
        for (auto& [id, argb] : changes)
            for (auto& s : t.slots)
                if (s.id == id) s.mapped = juce::Colour (argb);
        return t;
    }
    juce::Colour originalOf (const char* id)
    {
        for (auto& s : builtinThemes()[0].slots)
            if (s.id == id) return s.original;
        FAIL ("no slot " << id);
        return {};
    }
}

TEST_CASE("the built-in themes are Original, Light and Dusk; Original changes nothing")
{
    auto b = builtinThemes();
    REQUIRE (b.size() == 3);
    REQUIRE (b[0].name == "Original");
    REQUIRE (b[1].name == "Light");
    REQUIRE (b[2].name == "Dusk");
    REQUIRE (b[0].slots.size() == 21);
    for (auto& s : b[0].slots)
        REQUIRE (! s.mapped.has_value());
}

TEST_CASE("buildCube(Original) is the identity at every lattice point")
{
    const int n = 32;
    auto cube = buildCube (builtinThemes()[0], n);
    REQUIRE (cube.getSize() == (size_t) n * n * n * 4 * sizeof (float));
    auto* f = static_cast<const float*> (cube.getData());
    for (int b = 0; b < n; ++b)
        for (int g = 0; g < n; ++g)
            for (int r = 0; r < n; ++r, f += 4)
                REQUIRE (near ({ f[0], f[1], f[2] }, { r / 31.0f, g / 31.0f, b / 31.0f }, kTol));
}

TEST_CASE("a light theme maps in-between greys in between, so text edges get no halos")
{
    const auto t = originalWith ({ { "background", 0xffffffff }, { "text", 0xff141414 } });
    const auto bg = rgbOf (originalOf ("background")), text = rgbOf (originalOf ("text"));
    const auto halfway = mapped (t, mix (bg, text, 0.5f));
    REQUIRE (near (halfway, mix ({ 1, 1, 1 }, rgbOf (juce::Colour (0xff141414)), 0.5f), 3 * kTol));
}

TEST_CASE("a slot's original colour maps to its target")
{
    const auto t = originalWith ({ { "accent", 0xff2a6cf0 }, { "background", 0xfff0f0f0 }, { "text", 0xff101010 },
                                   { "module-time", 0xffd040a0 } });
    for (const char* id : { "accent", "background", "text", "module-time" })
    {
        juce::Colour target;
        for (auto& s : t.slots) if (s.id == id) target = *s.mapped;
        INFO (id);
        REQUIRE (near (mapped (t, rgbOf (originalOf (id))), rgbOf (target), 2 * kTol));
    }
}

TEST_CASE("a colour far from every slot is unchanged")
{
    auto t = builtinThemes()[1];   // Light: every grey moves
    for (auto& s : t.slots) if (s.id == "accent") s.mapped = juce::Colour (0xff2a6cf0);
    const Rgb far { 0.05f, 0.95f, 0.75f };
    for (auto& s : t.slots)
        REQUIRE (dist (far, rgbOf (s.original)) > 0.3f);
    REQUIRE (near (mapped (t, far), far, 2 * kTol));
}

TEST_CASE("the colour halfway between two slot originals maps between their targets")
{
    Theme t;
    t.name = "Two";
    t.slots.add ({ "a", juce::Colour (0xffe64d1a), juce::Colour (0xff1a4de6) });
    t.slots.add ({ "b", juce::Colour (0xffe6661a), juce::Colour (0xff1ae64d) });
    const auto a = rgbOf (t.slots[0].original), b = rgbOf (t.slots[1].original);
    const auto ta = rgbOf (*t.slots[0].mapped), tb = rgbOf (*t.slots[1].mapped);
    const auto out = mapped (t, mix (a, b, 0.5f));
    auto within = [] (float v, float x, float y) { return v >= std::min (x, y) - 2 * kTol && v <= std::max (x, y) + 2 * kTol; };
    REQUIRE (within (out.r, ta.r, tb.r));
    REQUIRE (within (out.g, ta.g, tb.g));
    REQUIRE (within (out.b, ta.b, tb.b));
}

TEST_CASE("a darker shade of an accent follows its slot")
{
    const auto t = originalWith ({ { "dot-magenta", 0xff2a6cf0 } });   // no other slot of that hue
    const auto half = mix ({ 0, 0, 0 }, rgbOf (originalOf ("dot-magenta")), 0.5f);
    REQUIRE (near (mapped (t, half), mix ({ 0, 0, 0 }, rgbOf (juce::Colour (0xff2a6cf0)), 0.5f), 3 * kTol));
}

TEST_CASE("theme store: built-in themes can't be renamed, trashed or overwritten")
{
    testutil::TempDir dir;
    ThemeStore store (dir.dir.getChildFile ("Themes"), dir.dir.getChildFile ("settings.json"));
    REQUIRE_FALSE (store.rename ("Original", "Mine"));
    REQUIRE_FALSE (store.trash ("Original"));
    REQUIRE_FALSE (store.save (builtinThemes()[1]));
    REQUIRE (store.all().size() == 3);
}

TEST_CASE("theme store: duplicate, edit, rename and trash a theme")
{
    testutil::TempDir dir;
    ThemeStore store (dir.dir.getChildFile ("Themes"), dir.dir.getChildFile ("settings.json"));
    const auto copy = store.duplicate ("Light");
    REQUIRE (copy == "Light copy");
    REQUIRE (store.duplicate ("Light") == "Light copy 2");
    auto t = *store.find (copy);
    t.slots.getReference (0).mapped = juce::Colour (0xff123456);
    REQUIRE (store.save (t));
    REQUIRE (store.find (copy)->slots[0].mapped == juce::Colour (0xff123456));
    store.setActive (copy);
    REQUIRE (store.rename (copy, "Paper"));
    REQUIRE (store.active().name == "Paper");          // the active theme follows a rename
    REQUIRE_FALSE (store.rename ("Paper", "Light"));   // names are unique
    REQUIRE (store.trash ("Paper"));
    REQUIRE (store.active().name == "Original");       // trashing the active theme falls back
    REQUIRE_FALSE (store.find ("Paper").has_value());
}

TEST_CASE("theme store: setActive notifies every listener in the process")
{
    testutil::TempDir dir;
    ThemeStore store (dir.dir.getChildFile ("Themes"), dir.dir.getChildFile ("settings.json"));
    struct Counter : juce::ChangeListener { int n = 0; void changeListenerCallback (juce::ChangeBroadcaster*) override { ++n; } } one, two;
    store.addChangeListener (&one);
    store.addChangeListener (&two);
    store.setActive ("Light");
    REQUIRE (one.n == 1);
    REQUIRE (two.n == 1);
    store.removeChangeListener (&one);
    store.removeChangeListener (&two);
}

TEST_CASE("theme store: the active theme is kept for the next session; unknown names fall back")
{
    testutil::TempDir dir;
    const auto themes = dir.dir.getChildFile ("Themes"), settings = dir.dir.getChildFile ("settings.json");
    ThemeStore (themes, settings).setActive ("Dusk");
    REQUIRE (ThemeStore (themes, settings).active().name == "Dusk");
    ShellSettings (settings).setTheme ("Gone");
    REQUIRE (ThemeStore (themes, settings).active().name == "Original");
}

TEST_CASE("settings written by two owners keep each other's changes")
{
    testutil::TempDir dir;
    const auto f = dir.dir.getChildFile ("settings.json");
    ShellSettings panel (f), themes (f);
    themes.setTheme ("Dusk");
    panel.setDrawerSide (DrawerSide::Right);   // must not put the old theme back
    ShellSettings again (f);
    REQUIRE (again.theme() == "Dusk");
    REQUIRE (again.drawerSide() == DrawerSide::Right);
}
