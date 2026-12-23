#include <catch2/catch_test_macros.hpp>
#include "core/FxpExport.h"
#include "core/Importer.h"
#include "core/StateExtract.h"
#include "TestUtil.h"

using namespace shapershell;

namespace
{
    BankLibrary makeLib (const juce::File& root)
    {
        return BankLibrary (root, [] (const juce::File& f) { return f.deleteRecursively(); });
    }

    juce::MemoryBlock bytes (const juce::File& f)
    {
        juce::MemoryBlock m;
        f.loadFileAsData (m);
        return m;
    }
}

TEST_CASE("makeFxp rebuilds ShaperBox's own .fxp files byte for byte")
{
    for (auto* name : { "BIOSPHERE-ASPEN (jasper).fxp", "BIOSPHERE-AUREA (jasper).fxp" })
    {
        INFO (name);
        auto f = testutil::bankFixtures().getChildFile ("files").getChildFile (name);
        auto blob = extractState (f);
        REQUIRE (blob.has_value());
        REQUIRE (makeFxp (*blob, 198147) == bytes (f));
    }
}

TEST_CASE("an exported bank re-imports to the same states, with safe file names")
{
    testutil::TempDir t;
    auto lib = makeLib (t.dir.getChildFile ("lib"));
    auto id = lib.createBank ("My Bank", {});
    auto a = *extractState (testutil::bankFixtures().getChildFile ("files/GOXAN-#DEEPINURMOM.fst"));
    auto b = *extractState (testutil::bankFixtures().getChildFile ("files/BIOSPHERE-AUREA (jasper).fxp"));
    REQUIRE (lib.addPreset (id, "A/B", a, {}).isNotEmpty());
    REQUIRE (lib.addPreset (id, "Aurea", b, {}).isNotEmpty());

    auto out = exportBank (lib, id, t.dir.getChildFile ("export"), 198147);
    REQUIRE (out.isDirectory());
    REQUIRE (out.getFileName() == "My Bank");
    auto files = out.findChildFiles (juce::File::findFiles, false, "*.fxp");
    REQUIRE (files.size() == 2);
    std::set<juce::String> got;
    for (auto& f : files)
    {
        REQUIRE_FALSE (f.getFileNameWithoutExtension().containsAnyOf ("/:"));
        auto s = extractState (f);
        REQUIRE (s.has_value());
        got.insert (testutil::md5 (*s));
    }
    REQUIRE (got == std::set<juce::String> { testutil::md5 (a), testutil::md5 (b) });
}

TEST_CASE("exporting a bank twice makes a second folder")
{
    testutil::TempDir t;
    auto lib = makeLib (t.dir.getChildFile ("lib"));
    auto id = lib.createBank ("X", {});
    auto preset = testutil::bankFixtures().getChildFile ("files/GOXAN-#DEEPINURMOM.fst");
    REQUIRE (lib.addPreset (id, "p", *extractState (preset), {}).isNotEmpty());
    auto dest = t.dir.getChildFile ("export");
    REQUIRE (exportBank (lib, id, dest, 198147).getFileName() == "X");
    REQUIRE (exportBank (lib, id, dest, 198147).getFileName() == "X 2");
}

TEST_CASE("exporting an unknown bank creates nothing")
{
    testutil::TempDir t;
    auto lib = makeLib (t.dir.getChildFile ("lib"));
    REQUIRE (exportBank (lib, "nope", t.dir.getChildFile ("export"), 198147) == juce::File());
    REQUIRE_FALSE (t.dir.getChildFile ("export").exists());
}

TEST_CASE("version numbers become ShaperBox's fxVersion")
{
    REQUIRE (fxVersionFromString ("3.6.3") == 198147u);
    REQUIRE (fxVersionFromString ("3.10.0") == 0x030a00u);
    REQUIRE (fxVersionFromString ("") == 0u);
}

TEST_CASE("the installed ShaperBox reports 3.6.3, and the BIOSPHERE bank exports to its original files", "[real]")
{
    if (juce::SystemStats::getEnvironmentVariable ("SHAPERSHELL_REAL_BANKS", {}).isEmpty())
        SKIP ("set SHAPERSHELL_REAL_BANKS=1 to run");
    auto v = shaperBoxFxVersion (juce::File ("/Library/Audio/Plug-Ins/VST3/ShaperBox 3.vst3"));
    REQUIRE (v == 198147u);

    juce::File src ("/Volumes/SANDISK USB/banks/shaperbox/Jasper - BIOSPHERE - SHAPERBOX BANK");
    REQUIRE (src.isDirectory());
    testutil::TempDir t;
    auto lib = makeLib (t.dir.getChildFile ("lib"));
    auto r = importFolder (src, "BIOSPHERE", lib);
    REQUIRE (r.imported == 50);
    auto out = exportBank (lib, r.bankId, t.dir.getChildFile ("export"), v);

    std::multiset<juce::String> originals, exported;
    for (auto& f : src.findChildFiles (juce::File::findFiles, true, "*.fxp"))
        if (! f.getFileName().startsWith ("._")) originals.insert (testutil::md5 (bytes (f)));
    for (auto& f : out.findChildFiles (juce::File::findFiles, false, "*.fxp"))
        exported.insert (testutil::md5 (bytes (f)));
    REQUIRE (originals.size() == 50);
    REQUIRE (exported == originals);
}

TEST_CASE ("an export names the presets it couldn't write")
{
    testutil::TempDir t;
    auto lib = makeLib (t.dir.getChildFile ("lib"));
    const auto id = lib.createBank ("X", {});
    lib.addPreset (id, "Here", juce::MemoryBlock ("x", 1), {});
    const auto gone = lib.addPreset (id, "Gone", juce::MemoryBlock ("y", 1), {});
    REQUIRE (lib.findPreset (gone)->file.deleteFile());
    juce::StringArray failed;
    const auto folder = exportBank (lib, id, t.dir.getChildFile ("export"), 1, &failed);
    REQUIRE (folder.getNumberOfChildFiles (juce::File::findFiles, "*.fxp") == 1);
    REQUIRE (failed == juce::StringArray { "Gone" });
}
