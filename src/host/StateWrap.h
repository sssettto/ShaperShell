#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

namespace shapershell::host
{
    enum class PluginFormat { AU, VST3 };

    // The state form the hosted ShaperBox accepts, built from a preset blob
    // ("#zip#\0" + zlib ValueTree) and ShaperBox's current host-side state
    // (used as the template). Empty if `current` is not recognised.
    juce::MemoryBlock wrapForShaperBox (const juce::MemoryBlock& blob, PluginFormat, const juce::MemoryBlock& current);

    // The raw preset blob inside a host-side state; empty if not found.
    juce::MemoryBlock unwrapFromShaperBox (const juce::MemoryBlock& hostState, PluginFormat);

    // Helpers, exposed for tests.
    juce::MemoryBlock auPluginState (const juce::MemoryBlock& classInfoPlist);
    juce::StringArray auKeys (const juce::MemoryBlock& classInfoPlist);
    juce::MemoryBlock vst3ComponentState (const juce::MemoryBlock& vst3HostState);
}
