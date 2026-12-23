#pragma once
#include <juce_core/juce_core.h>

namespace shapershell
{
    bool sameSound (const juce::MemoryBlock&, const juce::MemoryBlock&);

    // The module list ShaperBox's library stores for a preset: ids of modules whose
    // VISIBLE flag is set, "dynamics" named "compressor", "time" first, otherwise in
    // state order. Empty if the blob is not a ShaperBox state.
    juce::StringArray visibleModules (const juce::MemoryBlock& blob);
}

namespace shapershell
{
    struct ChainPart
    {
        juce::String module, source;
        juce::MemoryBlock state;
    };

    // Input states must be normalised by the same ShaperBox version as the blank.
    juce::MemoryBlock assembleChain (const juce::MemoryBlock& blank, const std::vector<ChainPart>& parts,
                                     const juce::String& name = "Random chain");
    juce::StringArray chainOrder (const juce::MemoryBlock&);
    // The same, without modules that are in the chain but switched off.
    juce::StringArray activeModules (const juce::MemoryBlock&);
}
