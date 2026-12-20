#include <catch2/catch_test_macros.hpp>
#include "core/ShaperShellState.h"
#include "TestUtil.h"

using namespace shapershell;

namespace
{
    juce::var block (const juce::String& id, const juce::String& name)
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("presetId", id);
        o->setProperty ("presetName", name);
        o->setProperty ("panelOpen", true);
        o->setProperty ("lastSection", "banks");
        return juce::var (o);
    }
}

TEST_CASE("ShaperShell's state packs and unpacks ShaperBox's state and its own settings")
{
    juce::MemoryBlock sb ("\x01\x02whatever ShaperBox's host state is\x00\xff", 36);
    auto packed = ShaperShellState::pack (sb, block ("GOXAN/Wave.sbstate", "Wave"));
    REQUIRE (std::memcmp (packed.getData(), "SPSH", 4) == 0);

    juce::MemoryBlock sbOut;
    juce::var shellOut;
    REQUIRE (ShaperShellState::unpack (packed, sbOut, shellOut));
    REQUIRE (sbOut == sb);
    REQUIRE (shellOut["presetId"].toString() == "GOXAN/Wave.sbstate");
    REQUIRE (shellOut["presetName"].toString() == "Wave");
    REQUIRE ((bool) shellOut["panelOpen"]);
    REQUIRE (shellOut["lastSection"].toString() == "banks");
}

TEST_CASE("a project saved before ShaperShell had its own state is read as ShaperBox's state")
{
    juce::MemoryBlock old;
    REQUIRE (testutil::fixtures().getChildFile ("host/vst3-state.bin").loadFileAsData (old));
    juce::MemoryBlock sbOut;
    juce::var shellOut;
    REQUIRE (ShaperShellState::unpack (old, sbOut, shellOut));
    REQUIRE (sbOut == old);
    REQUIRE_FALSE (shellOut.isObject());
}

TEST_CASE("damaged or empty state is rejected")
{
    juce::MemoryBlock sbOut;
    juce::var shellOut;
    REQUIRE_FALSE (ShaperShellState::unpack ({}, sbOut, shellOut));
    auto packed = ShaperShellState::pack (juce::MemoryBlock ("abc", 3), block ("x", "y"));
    juce::MemoryBlock cut (packed.getData(), 10);   // length field claims more than is there
    REQUIRE_FALSE (ShaperShellState::unpack (cut, sbOut, shellOut));
    juce::MemoryBlock future (packed);
    future[4] = 9;                                   // unknown version
    REQUIRE_FALSE (ShaperShellState::unpack (future, sbOut, shellOut));
}
