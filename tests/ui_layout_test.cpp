#include <catch2/catch_test_macros.hpp>
#include "ui/SectionView.h"
#include "ui/LookAndFeel.h"

using namespace shapershell;

TEST_CASE("bank chips wrap onto more rows instead of running off the edge")
{
    juce::StringArray labels { "AUDiOTRAUMA 30", "BIOSPHERE 50", "BLOSSOM 10", "EUROPE 16",
                               "GOXAN 73", "Life's Good 16", "MUSIQUE 20", "SPACELOVE 418" };
    juce::Array<juce::Rectangle<int>> r;
    auto h = ui::layoutChips (labels, 300, r);
    REQUIRE (r.size() == 8);
    std::set<int> rows;
    for (auto& b : r)
    {
        REQUIRE (b.getX() >= 0);
        REQUIRE (b.getRight() <= 300);
        rows.insert (b.getY());
    }
    REQUIRE (rows.size() >= 2);
    REQUIRE (h >= r.getLast().getBottom());

    juce::Array<juce::Rectangle<int>> one;
    auto h1 = ui::layoutChips ({ "GOXAN 73" }, 300, one);
    REQUIRE (h > h1);
}

TEST_CASE("a chip wider than the panel is cut to the panel's width")
{
    juce::Array<juce::Rectangle<int>> r;
    ui::layoutChips ({ juce::String::repeatedString ("VERYLONGNAME", 20) }, 120, r);
    REQUIRE (r.size() == 1);
    REQUIRE (r[0].getWidth() == 120);
}

TEST_CASE("no chips take no space")
{
    juce::Array<juce::Rectangle<int>> r;
    REQUIRE (ui::layoutChips ({}, 300, r) == 0);
    REQUIRE (r.isEmpty());
}

#include "ui/ImportDialog.h"

TEST_CASE("the import summary says what was imported, skipped and left out")
{
    shapershell::ImportReport r;
    r.imported = 73;
    r.duplicates = { "Deep/copy.fst" };
    r.notImported = { "Readme.pdf", "Follow me.url" };
    auto s = ui::importSummary ("GOXAN", r);
    REQUIRE (s.contains ("73 presets imported into GOXAN."));
    REQUIRE (s.contains ("1 exact copy skipped."));
    REQUIRE (s.contains ("2 files aren't ShaperBox presets"));
    REQUIRE (s.contains ("Readme.pdf"));

    shapershell::ImportReport none;
    REQUIRE (ui::importSummary ("X", none).contains ("No ShaperBox presets were found"));

    shapershell::ImportReport many;
    many.imported = 1;
    for (int i = 0; i < 30; ++i) many.notImported.add ("f" + juce::String (i) + ".txt");
    auto m = ui::importSummary ("X", many);
    REQUIRE (m.contains ("1 preset imported"));
    REQUIRE (m.contains ("and 20 more"));
}

#include "ui/DrawerLogic.h"

namespace
{
    using DL = ui::DrawerLogic;
    constexpr int H = 540;
    const juce::Point<int> edge { 2, 200 }, inDrawer { 150, 200 }, onShaperBox { 600, 200 }, offLeft { -40, 200 };
}

TEST_CASE("the drawer opens after the pointer rests on the left edge, not before")
{
    DL d;
    d.update (0, edge, H, false, false, false);
    d.update (200, edge, H, false, false, false);
    REQUIRE_FALSE (d.isOpen());
    d.update (260, edge, H, false, false, false);
    REQUIRE (d.isOpen());
}

TEST_CASE("passing over the edge, or dragging across it, doesn't open the drawer")
{
    DL d;
    d.update (0, edge, H, false, false, false);
    d.update (100, onShaperBox, H, false, false, false);
    d.update (400, edge, H, false, false, false);
    REQUIRE_FALSE (d.isOpen());                        // the wait starts again

    DL drag;
    for (int t = 0; t <= 1000; t += 50) drag.update (t, edge, H, true, false, false);
    REQUIRE_FALSE (drag.isOpen());
    drag.update (1050, edge, H, false, false, false);  // button released: the wait starts now
    drag.update (1200, edge, H, false, false, false);
    REQUIRE_FALSE (drag.isOpen());
    drag.update (1310, edge, H, false, false, false);
    REQUIRE (drag.isOpen());
}

TEST_CASE("the drawer stays open while the pointer is on it and closes shortly after it leaves")
{
    DL d;
    d.open();
    d.update (0, inDrawer, H, false, false, false);
    d.update (5000, inDrawer, H, true, false, false);   // clicking inside
    REQUIRE (d.isOpen());
    d.update (5100, offLeft, H, false, false, false);
    d.update (5500, offLeft, H, false, false, false);
    REQUIRE (d.isOpen());
    d.update (5650, offLeft, H, false, false, false);
    REQUIRE_FALSE (d.isOpen());
}

TEST_CASE("clicking on ShaperBox closes the drawer at once")
{
    DL d;
    d.open();
    d.update (0, onShaperBox, H, true, false, false);
    REQUIRE_FALSE (d.isOpen());
}

TEST_CASE("a menu, dialog or folder chooser keeps the drawer open")
{
    DL d;
    d.open();
    d.update (0, onShaperBox, H, true, true, false);
    d.update (3000, offLeft, H, false, true, false);
    REQUIRE (d.isOpen());
}

TEST_CASE("while typing a search, leaving doesn't close the drawer but clicking ShaperBox does")
{
    DL d;
    d.open();
    d.update (0, offLeft, H, false, false, true);
    d.update (3000, onShaperBox, H, false, false, true);
    REQUIRE (d.isOpen());
    d.update (3100, onShaperBox, H, true, false, true);
    REQUIRE_FALSE (d.isOpen());
}

TEST_CASE("after closing, the drawer reopens only once the pointer has left the edge and come back")
{
    DL d;
    d.open();
    d.close();
    d.update (0, edge, H, false, false, false);
    d.update (1000, edge, H, false, false, false);
    REQUIRE_FALSE (d.isOpen());
    d.update (1100, onShaperBox, H, false, false, false);
    d.update (1200, edge, H, false, false, false);
    d.update (1460, edge, H, false, false, false);
    REQUIRE (d.isOpen());
}

TEST_CASE("the handle sits beside ShaperBox: the window is ShaperBox plus the handle")
{
    using DL = ui::DrawerLogic;
    REQUIRE (DL::kHandle >= 12);
    REQUIRE (DL::windowWidthFor (812) == 812 + DL::kHandle);

    // left: handle at the window's left edge, ShaperBox to its right
    REQUIRE (DL::innerX (DrawerSide::Left) == DL::kHandle);
    REQUIRE (DL::drawerX (DrawerSide::Left, 828, 0.0f) == -DL::kWidth);          // only the handle shows
    REQUIRE (DL::drawerX (DrawerSide::Left, 828, 1.0f) == 0);
    // right: ShaperBox at 0, handle at the right edge
    REQUIRE (DL::innerX (DrawerSide::Right) == 0);
    REQUIRE (DL::drawerX (DrawerSide::Right, 828, 0.0f) == 828 - DL::kHandle);
    REQUIRE (DL::drawerX (DrawerSide::Right, 828, 1.0f) == 828 - DL::kHandle - DL::kWidth);

    // the rules see positions measured from the drawer's own edge
    REQUIRE (DL::fromEdge (DrawerSide::Left, { 3, 50 }, 828) == juce::Point<int> (3, 50));
    REQUIRE (DL::fromEdge (DrawerSide::Right, { 827, 50 }, 828) == juce::Point<int> (0, 50));
    REQUIRE (DL::fromEdge (DrawerSide::Right, { 500, 50 }, 828) == juce::Point<int> (327, 50));
}

TEST_CASE("handle arrows step without opening the drawer")
{
    using ui::DrawerLogic;
    using ui::HandlePart;
    constexpr int height = 800;
    constexpr int tabTop = (height - 80) / 2;
    REQUIRE (DrawerLogic::handlePartAt (tabTop - 11, height) == HandlePart::Previous);
    REQUIRE (DrawerLogic::handlePartAt (tabTop + 40, height) == HandlePart::Tab);
    REQUIRE (DrawerLogic::handlePartAt (tabTop + 91, height) == HandlePart::Next);
    REQUIRE (DrawerLogic::handlePartAt (10, height) == HandlePart::None);
    DrawerLogic drawer;
    drawer.update (0, { 2, tabTop - 11 }, height, false, false, false);
    drawer.update (1000, { 2, tabTop - 11 }, height, false, false, false);
    REQUIRE_FALSE (drawer.isOpen());
}

#include "ui/BrowserPanel.h"
#include "plugin/DefaultState.h"
#include "TestUtil.h"

TEST_CASE ("Save works in place only in banks made here")
{
    CatalogEntry entry;
    REQUIRE (ui::saveActionFor (nullptr) == ui::SaveAction::AskWhere);
    REQUIRE (ui::saveActionFor (&entry) == ui::SaveAction::AskWhere);
    entry.inBank = true;
    REQUIRE (ui::saveActionFor (&entry) == ui::SaveAction::AskWhere);
    entry.editable = true;
    REQUIRE (ui::saveActionFor (&entry) == ui::SaveAction::InPlace);
}

TEST_CASE ("the row menu and drop gaps use the displayed row geometry")
{
    auto catalog = std::make_shared<Catalog>();
    catalog->entries.resize (4);
    ui::PresetList list;
    list.setRows (catalog, { 0, 1, 2, 3 }, false, {});
    list.setSize (300, list.preferredHeight());
    REQUIRE (list.rowBounds (2).contains (list.menuArea (2)));
    REQUIRE (list.menuArea (2).getRight() == list.getWidth());
    REQUIRE (list.insertIndexAt (-10) == 0);
    REQUIRE (list.insertIndexAt (2 * list.kRowHeight + 1) == 2);
    REQUIRE (list.insertIndexAt (2 * list.kRowHeight + 20) == 3);
    REQUIRE (list.insertIndexAt (1000) == 4);
}

TEST_CASE ("default preset state is captured once and invalid capture is ignored")
{
    testutil::TempDir temp;
    auto file = temp.dir.getChildFile ("default.sbstate");
    REQUIRE (defaultShaperBoxState (file, [] { return juce::MemoryBlock(); }).isEmpty());
    REQUIRE_FALSE (file.existsAsFile());
    const juce::MemoryBlock blob ("#zip#\0state", 11);
    int captures = 0;
    auto capture = [&] { ++captures; return blob; };
    REQUIRE (defaultShaperBoxState (file, capture) == blob);
    REQUIRE (defaultShaperBoxState (file, capture) == blob);
    REQUIRE (captures == 1);
}

TEST_CASE ("opening either drawer covers exactly 300 units of the editor")
{
    REQUIRE (DL::kWidth == 300);
    REQUIRE (DL::kHandle == 16);
    for (auto width : { 480, 828, 1316, 1576 })
    {
        for (auto amount : { 0.f, 0.5f, 1.f })
        {
            const auto left = DL::drawerX (DrawerSide::Left, width, amount);
            const auto right = DL::drawerX (DrawerSide::Right, width, amount);
            REQUIRE (left + DL::kWidth == juce::roundToInt (300 * amount));
            REQUIRE (right == width - DL::kHandle - left - DL::kWidth);
        }
        DL drawer;
        drawer.open();
        drawer.update (0, { 315, 100 }, H, true, false, false);
        REQUIRE (drawer.isOpen());
        drawer.update (1, { 316, 100 }, H, true, false, true);
        REQUIRE_FALSE (drawer.isOpen());
    }
}

TEST_CASE ("the quick filters fit the drawer on one line")
{
    const int width = DL::kWidth - ui::kScrollBar - 2 * ui::kBrowserInset;
    juce::Array<juce::Rectangle<int>> chips;
    REQUIRE (ui::layoutChips ({ "All", "Favourites", "Recently used" }, width, chips) == ui::kChipHeight);
    REQUIRE (chips[1].getX() == chips[0].getRight() + ui::kChipGap);
    REQUIRE (chips[2].getRight() <= width);
}

namespace
{
    juce::MouseEvent pointerAt (juce::Component& component, int x, int y, bool dragged = false,
                                juce::ModifierKeys mods = juce::ModifierKeys::leftButtonModifier)
    {
        juce::Point<float> pt ((float) x, (float) y);
        return { juce::Desktop::getInstance().getMainMouseSource(), pt,
                 mods, 1, 0, 0, 0, 0,
                 &component, &component, {}, pt, {}, 1, dragged };
    }
}

TEST_CASE ("chip activation requires a click on the original target")
{
    ui::SectionView chips;
    chips.setTitle ("Test");
    chips.setSize (400, 80);
    chips.setChips ({ "One", "Two" });
    std::vector<int> clicks;
    chips.onClick = [&] (int i) { clicks.push_back (i); };
    const auto first = pointerAt (chips, 28, 39);
    chips.mouseDown (first);
    chips.mouseUp (pointerAt (chips, 91, 39));
    chips.mouseDown (first);
    chips.mouseUp (pointerAt (chips, 28, 39, true));
    REQUIRE (clicks.empty());
    chips.mouseDown (first);
    chips.mouseUp (first);
    REQUIRE (clicks == std::vector<int> { 0 });

    chips.setTopLeftPosition (120, 240);
    int target = -1;
    juce::Point<int> anchor;
    chips.onMenu = [&] (int i, juce::Point<int> screen) { target = i; anchor = screen; };
    const auto right = pointerAt (chips, 28, 39, false, juce::ModifierKeys::rightButtonModifier);
    chips.mouseDown (right);
    chips.mouseUp (right);
    REQUIRE (target == 0);
    REQUIRE (anchor == chips.localPointToGlobal (juce::Point<int> (28, 39)));
    REQUIRE (clicks.size() == 1);
}

TEST_CASE ("moving between a name, a heart and another row cancels the press")
{
    auto catalog = std::make_shared<Catalog>();
    catalog->entries.resize (2);
    ui::PresetList list;
    list.setRows (catalog, { 0, 1 }, false, {});
    list.setSize (500, list.preferredHeight());
    int loads = 0, hearts = 0, menus = 0;
    list.onMenu = [&] (int) { ++menus; };
    list.onLoad = [&] (int) { ++loads; };
    list.onToggleFavourite = [&] (int) { ++hearts; };
    const auto name = pointerAt (list, 40, 10);
    const auto heart = pointerAt (list, 15, 10);
    list.mouseDown (name);
    list.mouseUp (heart);
    list.mouseDown (heart);
    list.mouseUp (name);
    list.mouseDown (name);
    list.mouseUp (pointerAt (list, 40, list.kRowHeight + 2));
    REQUIRE (loads == 0);
    REQUIRE (hearts == 0);
    list.mouseDown (heart);
    list.mouseUp (heart);
    list.mouseDown (name);
    list.mouseUp (name);
    const auto menu = pointerAt (list, list.getWidth() - 10, 10);
    list.mouseDown (menu);
    list.mouseUp (menu);
    REQUIRE (menus == 1);
    REQUIRE (loads == 1);
    REQUIRE (hearts == 1);
}

TEST_CASE ("drawer tooltips wrap long names and stay clear of the pointer at either edge")
{
    ui::ShellLookAndFeel theme;
    const juce::Rectangle<int> panel (300, 540);
    const auto shortTip = theme.getTooltipBounds ("Settings", { 240, 25 }, panel);
    REQUIRE (shortTip.getY() > 25);
    for (const auto& text : { juce::String::repeatedString ("BIOSPHERE", 12),
                              juce::String::repeatedString ("Long bank name ", 8) })
    {
        for (const auto point : { juce::Point<int> (2, 18), juce::Point<int> (297, 525) })
        {
            const auto tip = theme.getTooltipBounds (text, point, panel);
            REQUIRE (panel.reduced (6).contains (tip));
            REQUIRE_FALSE (tip.contains (point));
            REQUIRE (tip.getHeight() > shortTip.getHeight());
        }
    }
}
