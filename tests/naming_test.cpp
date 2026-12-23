#include <catch2/catch_test_macros.hpp>
#include "core/Naming.h"

using namespace shapershell;

TEST_CASE("bank names are cleaned of pack decorations")
{
    REQUIRE (cleanBankName ("! ## AUDiOTRAUMA - SHAPERBOX 3 BANK") == "AUDiOTRAUMA");
    REQUIRE (cleanBankName ("BIOSPHERE SHAPERBOX 3 BANK (@prod_jasper)") == "BIOSPHERE");
    REQUIRE (cleanBankName ("GOXAN SH3 Bank") == "GOXAN");
    REQUIRE (cleanBankName ("Life's Good") == "Life's Good");
    REQUIRE (cleanBankName ("Jasper - BIOSPHERE - SHAPERBOX BANK") == "Jasper - BIOSPHERE");
    REQUIRE (cleanBankName ("MUSIQUE Presets") == "MUSIQUE");
}

TEST_CASE("a bank name is never cleaned to nothing")
{
    REQUIRE (cleanBankName ("!!!") == "!!!");
    REQUIRE (cleanBankName ("ShaperBox Bank") == "ShaperBox Bank");
}

TEST_CASE("preset names lose the [SHAPERBOX] prefix and come back NFC")
{
    REQUIRE (cleanPresetName ("[SHAPERBOX] 001 ALX") == "001 ALX");
    REQUIRE (cleanPresetName ("  Wave  ") == "Wave");
    // "エクソディア" written decomposed (NFD): ク + combining dakuten etc.
    auto nfd = juce::String (juce::CharPointer_UTF8 ("\xe3\x82\xa8\xe3\x82\xaf\xe3\x82\xbd\xe3\x83\x86\xe3\x82\x99\xe3\x82\xa3\xe3\x82\xa2"));
    auto nfc = juce::String (juce::CharPointer_UTF8 ("\xe3\x82\xa8\xe3\x82\xaf\xe3\x82\xbd\xe3\x83\x87\xe3\x82\xa3\xe3\x82\xa2"));
    REQUIRE (cleanPresetName (nfd) == nfc);
}

TEST_CASE ("file names follow Windows' extra rules there")
{
    REQUIRE (safeFileName ("What? <loud> \"mix\" * | a/b", true) == "What_ _loud_ _mix_ _ _ a_b");
    REQUIRE (safeFileName ("Slow...", true) == "Slow");
    REQUIRE (safeFileName ("???", true) == "___");
    REQUIRE (safeFileName ("con", true) == "_con");
    REQUIRE (safeFileName ("COM1.old", true) == "_COM1.old");
    REQUIRE (safeFileName ("Comet", true) == "Comet");
    REQUIRE (safeFileName ("What?", false) == "What?");
}
