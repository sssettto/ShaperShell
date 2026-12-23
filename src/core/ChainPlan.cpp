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

ChainPlan planChain (const Catalog& catalog, const std::vector<int>& entries, const ChainHabits& habits,
                     Wildness wildness, juce::Random& rng)
{
    auto found = chainModules (catalog, entries);
    if (found.size() < 2) return {};
    juce::StringArray modules;
    for (const auto& [module, presets] : found) modules.add (module);
    ChainPlan plan;
    plan.size = juce::jmin (found.size(), (size_t) habits.pickLength (wildness, rng));
    for (const auto& module : habits.pickModules (modules, (int) plan.size, wildness, rng))
    {
        // Keep every fallback. A rare enabled donor may be the last candidate.
        auto& presets = found[module];
        for (size_t n = 0; n < presets.size(); ++n)
            std::swap (presets[n], presets[n + (size_t) rng.nextInt ((int) (presets.size() - n))]);
        plan.slots.push_back ({ module, std::move (presets) });
    }
    return plan;
}
}
