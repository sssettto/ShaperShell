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
                                  host::PluginFormat format, const ChainHabits& habits, Wildness wildness,
                                  juce::Random& rng, const juce::String& name)
{
    const auto plan = planChain (catalog, entries, habits, wildness, rng);
    if (plan.slots.empty()) return {};
    if (! box.isLoaded() || box.format() != format)
    {
        juce::String error;
        if (! box.load (format, 44100, 512, error)) return {};
        blank = host::unwrapFromShaperBox (box.getState(), format);
    }

    RandomChain chain;
    struct Found { ChainPart part; juce::String source; };
    std::map<juce::String, Found> found;
    for (const auto& slot : plan.slots)
    {
        if (found.size() == plan.size) break;
        for (int i : slot.candidates)
        {
            const auto& entry = catalog.entries[(size_t) i];
            juce::MemoryBlock saved;
            if (! entry.file.loadFileAsData (saved) || ! box.setPresetBlob (saved)) continue;
            auto state = host::unwrapFromShaperBox (box.getState(), format);
            // Skip a module that is switched off, or that the library lists but the preset lacks.
            if (! activeModules (state).contains (slot.module)) continue;
            found[slot.module] = { { slot.module, entry.name, std::move (state) }, entry.origin + " / " + entry.name };
            break;
        }
    }
    // Ordered last, so a spare that stood in for another module gets a sensible place too.
    juce::StringArray modules;
    for (const auto& [module, f] : found) modules.add (module);
    std::vector<ChainPart> parts;
    for (const auto& module : habits.order (modules, wildness, rng))
    {
        parts.push_back (found[module].part);
        chain.recipe.add (moduleName (module) + juce::String::fromUTF8 (" \xc2\xb7 ") + found[module].source);
    }
    if (parts.size() >= 2) chain.state = assembleChain (blank, parts, name);
    return chain;
}
}
