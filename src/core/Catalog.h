#pragma once
#include "BankLibrary.h"
#include "ShaperBoxLibrary.h"
#include <vector>

namespace shapershell
{
    // Everything the browser lists: ShaperShell's banks plus ShaperBox's own library.
    struct CatalogEntry
    {
        juce::String key;       // bank:<uuid> or sb:<hash>
        juce::String id;        // stable preset id saved with the project
        juce::String name, origin;   // origin: bank name, "Category / Sub", "Community", "Your presets"
        juce::StringArray modules;
        juce::File file;        // the raw "#zip#" state
        juce::String presetId, bankId;
        bool editable = false, inBank = false;
    };

    struct CatalogGroup
    {
        juce::String label, bankId;   // bankId only for ShaperShell banks
        std::vector<int> entries;     // indexes into Catalog::entries, in list order
    };

    struct CatalogCategory
    {
        juce::String label;
        CatalogGroup all;                  // every sub-pack, in order
        std::vector<CatalogGroup> subs;    // "Sidechain@Ducking" -> "Ducking"
    };

    struct Catalog
    {
        std::vector<CatalogEntry> entries;
        std::vector<CatalogGroup> banks;
        std::vector<CatalogCategory> categories;   // ShaperBox's factory packs; "Banks@" packs left out
        CatalogGroup community, mine;
        std::map<juce::String, int> byKey;

        std::map<juce::String, juce::String> aliases;
        int indexOfId (const juce::String&) const;
        int indexOfKey (const juce::String& key) const;
        std::vector<int> search (const juce::String& text) const;   // name contains text, any case
    };

    // Not thread-bound: call it on a background thread.
    Catalog buildCatalog (const BankLibrary&, const SbIndex&);
}
