#include "Catalog.h"

namespace shapershell
{
int Catalog::indexOfKey (const juce::String& key) const
{
    auto it = byKey.find (key);
    return it != byKey.end() ? it->second : -1;
}

int Catalog::indexOfId (const juce::String& id) const
{
    if (auto it = aliases.find (id); it != aliases.end()) return indexOfKey (it->second);
    return indexOfKey (id);
}

std::vector<int> Catalog::search (const juce::String& text) const
{
    std::vector<int> out;
    auto needle = text.trim();
    for (int i = 0; i < (int) entries.size(); ++i)
        if (needle.isEmpty() || entries[(size_t) i].name.containsIgnoreCase (needle))
            out.push_back (i);
    return out;
}

Catalog buildCatalog (const BankLibrary& lib, const SbIndex& idx)
{
    Catalog c;
    auto add = [&c] (CatalogEntry e)
    {
        const int i = (int) c.entries.size();
        c.byKey.emplace (e.key, i);   // first one wins if the same preset is listed twice
        c.entries.push_back (std::move (e));
        return i;
    };
    auto addSb = [&add] (const SbPreset& p, const juce::String& origin)
    {
        return add ({ "sb:" + p.hash, "sb:" + p.hash, p.name, origin, p.modules, p.datFile, {}, {}, false, false });
    };

    for (auto& b : lib.banks())
    {
        CatalogGroup g { b.displayName, b.id, {} };
        for (auto& p : lib.presets (b.id))
        {
            const auto id = p.id.isEmpty() ? p.legacyId : p.key;
            if (p.id.isNotEmpty())
            {
                if (p.legacyKey.isNotEmpty()) c.aliases.emplace (p.legacyKey, p.key);
                if (p.legacyId.isNotEmpty()) c.aliases.emplace (p.legacyId, p.key);
            }
            g.entries.push_back (add ({ p.key, id, p.name, b.displayName, p.modules, p.file,
                                        p.id, b.id, b.madeHere, true }));
        }
        c.banks.push_back (std::move (g));
    }

    // Factory packs: "Category@Sub" grouped by category; "Showcase" first, then A–Z.
    std::map<juce::String, CatalogCategory> cats;
    for (auto& [pack, presets] : idx.factory)
    {
        auto cat = pack.upToFirstOccurrenceOf ("@", false, false);
        auto sub = pack.fromFirstOccurrenceOf ("@", false, false);
        auto& cc = cats[cat];
        cc.label = cat;
        CatalogGroup g { sub.isEmpty() ? cat : sub, {}, {} };
        for (auto& p : presets)
        {
            auto i = addSb (p, sub.isEmpty() ? cat : cat + " / " + sub);
            g.entries.push_back (i);
            cc.all.entries.push_back (i);
        }
        if (sub.isNotEmpty()) cc.subs.push_back (std::move (g));
    }
    if (auto it = cats.find ("Showcase"); it != cats.end())
    {
        c.categories.push_back (std::move (it->second));
        cats.erase (it);
    }
    for (auto& [name, cc] : cats) c.categories.push_back (std::move (cc));
    for (auto& cc : c.categories) cc.all.label = cc.label;

    c.community.label = "Community";
    for (auto& p : idx.community) c.community.entries.push_back (addSb (p, "Community"));
    c.mine.label = "Your presets";
    for (auto& p : idx.mine) c.mine.entries.push_back (addSb (p, "Your presets"));
    return c;
}
}
