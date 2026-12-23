#include <catch2/catch_test_macros.hpp>
#include "host/StateWrap.h"

using namespace shapershell::host;

static juce::MemoryBlock load (const char* rel)
{
    juce::MemoryBlock m;
    REQUIRE (juce::File (SHAPERSHELL_FIXTURES).getChildFile (rel).loadFileAsData (m));
    return m;
}

#if JUCE_MAC
TEST_CASE("AU wrap puts the blob under jucePluginState and keeps the other keys")
{
    auto current = load ("host/au-classinfo.bin");
    auto blob = load ("state.dat");
    auto wrapped = wrapForShaperBox (blob, PluginFormat::AU, current);
    REQUIRE (auPluginState (wrapped) == blob);
    REQUIRE (auKeys (wrapped) == auKeys (current));
}
#endif

TEST_CASE("VST3 wrap replaces the component state but keeps JUCE's private trailer")
{
    auto current = load ("host/vst3-state.bin");
    auto blob = load ("state.dat");
    auto wrapped = wrapForShaperBox (blob, PluginFormat::VST3, current);
    auto comp = vst3ComponentState (wrapped);
    auto oldComp = vst3ComponentState (current);
    REQUIRE (comp.getSize() > blob.getSize());
    REQUIRE (juce::MemoryBlock (comp.getData(), blob.getSize()) == blob);
    auto trailerLen = comp.getSize() - blob.getSize();
    REQUIRE (juce::MemoryBlock (static_cast<const char*> (comp.getData()) + blob.getSize(), trailerLen)
             == juce::MemoryBlock (static_cast<const char*> (oldComp.getData()) + oldComp.getSize() - trailerLen, trailerLen));
}

TEST_CASE("unwrap returns the raw blob from either format")
{
    auto blob = load ("state.dat");
   #if JUCE_MAC
    REQUIRE (unwrapFromShaperBox (wrapForShaperBox (blob, PluginFormat::AU, load ("host/au-classinfo.bin")), PluginFormat::AU) == blob);
   #endif
    REQUIRE (unwrapFromShaperBox (wrapForShaperBox (blob, PluginFormat::VST3, load ("host/vst3-state.bin")), PluginFormat::VST3) == blob);
}

TEST_CASE("wrap of garbage current state returns empty")
{
    juce::MemoryBlock junk ("nope", 4);
    REQUIRE (wrapForShaperBox (load ("state.dat"), PluginFormat::AU, junk).isEmpty());
    REQUIRE (wrapForShaperBox (load ("state.dat"), PluginFormat::VST3, junk).isEmpty());
}
