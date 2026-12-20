#pragma once
#include <juce_core/juce_core.h>
#include <map>

namespace shapershell
{
    struct SbPreset
    {
        juce::String hash, name, author;
        juce::StringArray modules;
        juce::File datFile;   // <lib>/<h0>/<h1>/<hash>.dat
    };

    struct SbIndex
    {
        std::map<juce::String, juce::Array<SbPreset>> factory;     // "Category@Sub" (or "Showcase") -> by position
        juce::Array<SbPreset> community, mine;
        std::map<juce::String, juce::Array<SbPreset>> banksPacks;  // "Banks@X" packs -> X
        bool fromCache = false;
    };

    // A read-only view of ShaperBox's own preset library. Never writes to it.
    class ShaperBoxLibrary
    {
    public:
        static juce::File defaultDir();   // ~/Library/Cableguys/ShaperBox3
        explicit ShaperBoxLibrary (juce::File libDir = defaultDir());

        // Never throws. If the database can't be read (missing, locked), returns the
        // last good index (empty if none) with fromCache = true.
        SbIndex refresh();

    private:
        juce::File dir;
        SbIndex lastGood;
    };
}
