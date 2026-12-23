#include "ChainPlan.h"

namespace shapershell
{
std::map<juce::String, std::vector<int>> chainModules (const Catalog& catalog, const std::vector<int>& entries)
{
    std::map<juce::String, std::vector<int>> found;
    for (int i : entries)
        for (const auto& id : catalog.entries[(size_t) i].modules)
            if (id != "oscilloscope" && id != "empty")
                found[id == "compressor" ? juce::String ("dynamics") : id].push_back (i);
    return found;
}

std::vector<ChainSlot> planChain (const Catalog& catalog, const std::vector<int>& entries, juce::Random& rng)
{
    const auto found = chainModules (catalog, entries);
    if (found.size() < 2) return {};
    std::vector<ChainSlot> slots;
    for (const auto& [module, presets] : found)
    {
        ChainSlot slot { module, {} };
        // A few tries each, in case a preset's file is missing or damaged.
        for (int n = 0; n < 3; ++n)
            slot.candidates.push_back (presets[(size_t) rng.nextInt ((int) presets.size())]);
        slots.push_back (std::move (slot));
    }
    for (int i = (int) slots.size(); --i > 0;)
        std::swap (slots[(size_t) i], slots[(size_t) rng.nextInt (i + 1)]);
    slots.resize (juce::jmin (slots.size(), (size_t) (2 + rng.nextInt (4))));
    return slots;
}
}
