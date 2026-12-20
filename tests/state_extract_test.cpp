#include <catch2/catch_test_macros.hpp>
#include "core/StateExtract.h"
#include "core/StateInfo.h"
#include "TestUtil.h"

using namespace shapershell;

TEST_CASE("extractState matches the reference tool on one preset per bank")
{
    auto golden = testutil::readGolden (testutil::bankFixtures().getChildFile ("golden.csv"));
    REQUIRE (golden.size() == 9);   // .fst/.fxp only; sample.vstpreset/.aupreset are tested separately
    for (auto& [rel, g] : golden)
    {
        auto f = testutil::bankFixtures().getChildFile ("files").getChildFile (rel);
        INFO (rel.toStdString());
        REQUIRE (f.existsAsFile());
        auto blob = extractState (f);
        REQUIRE (blob.has_value());
        REQUIRE (testutil::md5 (*blob) == g.md5);
    }
}

TEST_CASE("a truncated preset gives no state")
{
    testutil::TempDir t;
    auto src = testutil::bankFixtures().getChildFile ("files/GOXAN-#DEEPINURMOM.fst");
    juce::MemoryBlock all;
    REQUIRE (src.loadFileAsData (all));
    auto cut = t.dir.getChildFile ("cut.fst");
    REQUIRE (cut.replaceWithData (all.getData(), 200));
    REQUIRE_FALSE (extractState (cut).has_value());
}

TEST_CASE("a text file gives no state")
{
    testutil::TempDir t;
    auto txt = t.dir.getChildFile ("readme.txt");
    REQUIRE (txt.replaceWithText ("hello #zip# nothing here"));
    REQUIRE_FALSE (extractState (txt).has_value());
}

TEST_CASE("detectFormat goes by extension, ignoring case")
{
    REQUIRE (detectFormat (juce::File ("/x/X.FXP")) == PresetFormat::Fxp);
    REQUIRE (detectFormat (juce::File ("/x/a.fst")) == PresetFormat::Fst);
    REQUIRE (detectFormat (juce::File ("/x/a.vstpreset")) == PresetFormat::VstPreset);
    REQUIRE (detectFormat (juce::File ("/x/a.aupreset")) == PresetFormat::AuPreset);
    REQUIRE (detectFormat (juce::File ("/x/a.pdf")) == PresetFormat::Unknown);
}

TEST_CASE("all bank presets on the USB match the reference tool (state and module list)", "[real]")
{
    if (juce::SystemStats::getEnvironmentVariable ("SHAPERSHELL_REAL_BANKS", {}).isEmpty())
        SKIP ("set SHAPERSHELL_REAL_BANKS=1 to run");
    juce::File repo (SHAPERSHELL_REPO);
    testutil::TempDir t;
    auto csv = t.dir.getChildFile ("real.csv");
    juce::StringArray folders { "/Volumes/SANDISK USB/banks/shaperbox",
                                juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Cableguys").getFullPathName() };
    juce::ChildProcess py;
    juce::StringArray cmd { "/usr/bin/python3", "-I", repo.getChildFile ("tools/golden.py").getFullPathName(), csv.getFullPathName() };
    cmd.addArray (folders);
    REQUIRE (py.start (cmd));
    py.waitForProcessToFinish (600000);
    int checked = 0, matched = 0;
    for (auto& folder : folders)
    {
        // golden.py writes paths relative to each folder; try both roots.
        for (auto& [rel, g] : testutil::readGolden (csv))
        {
            auto f = juce::File (folder).getChildFile (rel);
            if (! f.existsAsFile()) continue;
            ++checked;
            auto blob = extractState (f);
            if (blob && testutil::md5 (*blob) == g.md5 && visibleModules (*blob) == g.modules) ++matched;
            else UNSCOPED_INFO ("mismatch: " << f.getFullPathName());
        }
    }
    std::cout << matched << "/" << checked << " match\n";
    REQUIRE (checked == 685);
    REQUIRE (matched == checked);
}

TEST_CASE("a .vstpreset saved by ShaperBox gives the same state")
{
    juce::MemoryBlock ref;
    REQUIRE (testutil::fixtures().getChildFile ("state.dat").loadFileAsData (ref));
    auto blob = extractState (testutil::fixtures().getChildFile ("files/sample.vstpreset"));
    REQUIRE (blob.has_value());
    REQUIRE (testutil::sameState (testutil::decodeBlob (*blob), testutil::decodeBlob (ref)));
}

TEST_CASE("an .aupreset saved by ShaperBox gives the same state")
{
    juce::MemoryBlock ref;
    REQUIRE (testutil::fixtures().getChildFile ("state.dat").loadFileAsData (ref));
    auto blob = extractState (testutil::fixtures().getChildFile ("files/sample.aupreset"));
    REQUIRE (blob.has_value());
    REQUIRE (testutil::sameState (testutil::decodeBlob (*blob), testutil::decodeBlob (ref)));
}

TEST_CASE("an .aupreset without ShaperBox data gives no state")
{
    testutil::TempDir t;
    auto f = t.dir.getChildFile ("empty.aupreset");
    REQUIRE (f.replaceWithText (R"(<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict><key>name</key><string>x</string><key>data</key><data>AAAA</data></dict></plist>)"));
    REQUIRE_FALSE (extractState (f).has_value());
}
