#include "RandomChain.h"
#include "core/ChainPlan.h"
#include "core/StateInfo.h"

namespace shapershell
{
juce::String moduleName (const juce::String& id)
{
    if (id == "dynamics") return "Compressor";
    return id.substring (0, 1).toUpperCase() + id.substring (1);
}

RandomChain ChainWorkshop::build (const Catalog& catalog, const std::vector<int>& entries,
                                  host::PluginFormat format, juce::Random& rng, const juce::String& name)
{
    const auto plan = planChain (catalog, entries, rng);
    if (plan.slots.empty()) return {};
    if (! box.isLoaded() || box.format() != format)
    {
        juce::String error;
        if (! box.load (format, 44100, 512, error)) return {};
        blank = host::unwrapFromShaperBox (box.getState(), format);
    }

    RandomChain chain;
    std::vector<ChainPart> parts;
    for (const auto& slot : plan.slots)
    {
        if (parts.size() == plan.size) break;
        for (int i : slot.candidates)
        {
            const auto& entry = catalog.entries[(size_t) i];
            juce::MemoryBlock saved;
            if (! entry.file.loadFileAsData (saved) || ! box.setPresetBlob (saved)) continue;
            auto state = host::unwrapFromShaperBox (box.getState(), format);
            // Skip a module that is switched off, or that the library lists but the preset lacks.
            if (! activeModules (state).contains (slot.module)) continue;
            parts.push_back ({ slot.module, entry.name, std::move (state) });
            chain.recipe.add (moduleName (slot.module) + juce::String::fromUTF8 (" \xc2\xb7 ") + entry.origin + " / " + entry.name);
            break;
        }
    }
    if (parts.size() >= 2) chain.state = assembleChain (blank, parts, name);
    return chain;
}
}
