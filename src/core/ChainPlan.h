#pragma once
#include "Catalog.h"
#include "ChainHabits.h"

namespace shapershell
{
    // One module of a random chain: which module, and presets that could supply it, best first.
    struct ChainSlot
    {
        juce::String module;           // ShaperBox's state id, e.g. "dynamics" for the Compressor
        std::vector<int> candidates;   // different presets, as indexes into Catalog::entries; later ones are fallbacks
    };

    // The modules a chain can use from these presets, by state id. Oscilloscope only draws
    // the signal, and "empty" is how ShaperBox 2 presets mark a chain with no modules: both left out.
    std::map<juce::String, std::vector<int>> chainModules (const Catalog&, const std::vector<int>& entries);

    struct ChainPlan
    {
        std::vector<ChainSlot> slots;   // every usable module, the ones to use first; not in chain order
        size_t size = 0;                // how many the chain should have; the rest are spares
    };

    // Chooses the modules for a chain and presets to take them from. Empty with fewer than two modules.
    ChainPlan planChain (const Catalog&, const std::vector<int>& entries, const ChainHabits&, Wildness, juce::Random&);
}
