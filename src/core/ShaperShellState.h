#pragma once
#include <juce_core/juce_core.h>

namespace shapershell
{
    // ShaperShell's saved state: "SPSH", uint32 version 1, uint32 length + ShaperBox's
    // host-side state, then JSON of ShaperShell's own settings (presetId, presetName,
    // panelOpen, lastSection). All integers little-endian.
    struct ShaperShellState
    {
        static juce::MemoryBlock pack (const juce::MemoryBlock& sbState, const juce::var& shellBlock);

        // Bytes without the "SPSH" magic (projects saved by early builds) are taken whole as
        // ShaperBox's state, with an empty shellBlock. False if empty or damaged.
        static bool unpack (const juce::MemoryBlock&, juce::MemoryBlock& sbState, juce::var& shellBlock);
    };
}
