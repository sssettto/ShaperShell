#include <catch2/catch_test_macros.hpp>
#include "core/StateInfo.h"
#include "TestUtil.h"

using namespace shapershell;

namespace
{
    juce::MemoryBlock sound (int amount, int stamp)
    {
        juce::ValueTree root ("PluginState");
        root.setProperty ("timestamp", stamp, nullptr);
        juce::ValueTree module ("TestModule");
        module.setProperty ("amount", amount, nullptr);
        root.addChild (module, -1, nullptr);
        juce::MemoryOutputStream output;
        output.write ("#zip#\0", 6);
        {
            juce::GZIPCompressorOutputStream stream (output);
            root.writeToStream (stream);
        }
        return output.getMemoryBlock();
    }
}

TEST_CASE ("only the volatile timestamp is ignored when comparing preset sounds")
{
    REQUIRE (sameSound (sound (1, 1), sound (1, 1)));
    REQUIRE (sameSound (sound (1, 1), sound (1, 2)));
    REQUIRE_FALSE (sameSound (sound (1, 1), sound (2, 1)));
    REQUIRE_FALSE (sameSound (juce::MemoryBlock ("damaged", 7), juce::MemoryBlock ("damaged", 7)));
}
