#pragma once
#include <juce_core/juce_core.h>
#include <functional>

namespace shapershell
{
    inline juce::MemoryBlock defaultShaperBoxState (const juce::File& cache,
                                                   const std::function<juce::MemoryBlock()>& capture)
    {
        auto valid = [] (const juce::MemoryBlock& state)
        {
            return state.getSize() > 6 && std::memcmp (state.getData(), "#zip#\0", 6) == 0;
        };
        juce::MemoryBlock state;
        if (cache.loadFileAsData (state) && valid (state)) return state;
        state = capture();
        if (! valid (state)) return {};
        if (cache.getParentDirectory().createDirectory())
            cache.replaceWithData (state.getData(), state.getSize());
        return state;
    }
}
