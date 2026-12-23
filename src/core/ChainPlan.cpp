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

ChainPlan planChain (const Catalog& catalog, const std::vector<int>& entries, juce::Random& rng)
{
    auto found = chainModules (catalog, entries);
    if (found.size() < 2) return {};
    ChainPlan plan;
    for (auto& [module, presets] : found)
    {
        // A few to try, in case a preset has the module switched off or its file is damaged.
        const size_t tries = juce::jmin (presets.size(), (size_t) 8);
        for (size_t n = 0; n < tries; ++n)
            std::swap (presets[n], presets[n + (size_t) rng.nextInt ((int) (presets.size() - n))]);
        presets.resize (tries);
        plan.slots.push_back ({ module, std::move (presets) });
    }
    for (int i = (int) plan.slots.size(); --i > 0;)
        std::swap (plan.slots[(size_t) i], plan.slots[(size_t) rng.nextInt (i + 1)]);
    plan.size = juce::jmin (plan.slots.size(), (size_t) (2 + rng.nextInt (4)));
    return plan;
}
}
