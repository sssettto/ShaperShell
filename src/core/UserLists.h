#pragma once
#include <juce_core/juce_core.h>
#include <set>
#include <map>

namespace shapershell
{
    // md5 hex of a state blob: how favourites and recents name a preset.
    juce::String presetKey (const juce::MemoryBlock& blob);

    // Favourites and recently used presets, across all banks: <root>/favourites.json, <root>/recent.json.
    class UserLists
    {
    public:
        static juce::File defaultRoot();   // ~/Music/Unbox
        static juce::File rootIn (const juce::File& music);   // or ShaperShell, the plugin's first name, if only that exists
        explicit UserLists (juce::File root = defaultRoot());

        bool isFavourite (const juce::String& key) const;
        void setFavourite (const juce::String& key, bool on);
        juce::StringArray favourites() const;            // in the order favourited

        void noteLoaded (const juce::String& key);       // newest first, no duplicates, max 50
        juce::StringArray recent() const;

        void rekey (const std::map<juce::String, juce::String>&);
        static juce::StringArray existing (const juce::StringArray& keys, const std::set<juce::String>& known);

    private:
        juce::File root;
        juce::StringArray favs, recents;
    };
}
