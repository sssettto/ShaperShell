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

bool ChainDraft::advance (const Catalog& catalog, ChainCache* cache)
{
    if (! normalised.isEmpty())
    {
        const auto& current = plan.slots[slot];
        if (activeModules (normalised).contains (current.module))
        {
            const auto& entry = catalog.entries[(size_t) current.candidates[candidate - 1]];
            found[current.module] = { { current.module, entry.name, std::move (normalised) },
                                      entry.origin + " / " + entry.name };
            ++slot;
            candidate = 0;
        }
        normalised.reset();
    }

    while (slot < plan.slots.size() && found.size() < plan.size)
    {
        const auto& current = plan.slots[slot];
        while (candidate < current.candidates.size())
        {
            const auto& entry = catalog.entries[(size_t) current.candidates[candidate++]];
            if (cache && entry.inBank && ! cache->modulesOf (entry.file).contains (current.module)) continue;
            donor.reset();
            if (entry.file.loadFileAsData (donor) && visibleModules (donor).size() > 0) return true;
        }
        ++slot;
        candidate = 0;
    }
    return false;
}

void ChainDraft::finish (const ChainHabits& habits, Wildness wildness, juce::Random& rng,
                         const juce::String& name)
{
    juce::StringArray modules;
    for (const auto& [module, part] : found) modules.add (module);
    std::vector<ChainPart> parts;
    for (const auto& module : habits.order (modules, wildness, rng))
    {
        auto& source = found.at (module);
        parts.push_back (std::move (source.first));
        result.recipe.add (moduleName (module) + juce::String::fromUTF8 (" · ") + source.second);
    }
    if (parts.size() >= 2) result.state = assembleChain (blank, parts, name);
}

bool ChainWorkshop::convert (ChainDraft& draft, host::PluginFormat format)
{
    if (! box.isLoaded() || box.format() != format)
    {
        juce::String error;
        if (! box.load (format, 44100, 512, error)) return false;
        blank = host::unwrapFromShaperBox (box.getState(), format);
    }
    if (draft.blank.isEmpty()) draft.blank = blank;
    if (box.setPresetBlob (draft.donor))
        draft.normalised = host::unwrapFromShaperBox (box.getState(), format);
    return true;
}

RandomChain ChainWorkshop::build (const Catalog& catalog, const std::vector<int>& entries,
                                  host::PluginFormat format, const ChainHabits& habits, Wildness wildness,
                                  juce::Random& rng, const juce::String& name)
{
    ChainDraft draft;
    draft.plan = planChain (catalog, entries, habits, wildness, rng);
    while (draft.advance (catalog))
        if (! convert (draft, format)) return {};
    draft.finish (habits, wildness, rng, name);
    return std::move (draft.result);
}
}
