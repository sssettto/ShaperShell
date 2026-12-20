#include <catch2/catch_test_macros.hpp>
#include "ui/SectionView.h"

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
