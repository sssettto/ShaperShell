#pragma once
#include "host/HostedShaperBox.h"
#include "core/Catalog.h"
#include "core/ChainHabits.h"

namespace shapershell
{
    struct RandomChain
    {
        juce::MemoryBlock state;     // a raw "#zip#" preset
        juce::StringArray recipe;    // chain order: "Time \u00b7 BIOSPHERE / ASPEN"
    };

    // Builds random chains. Presets come from many ShaperBox versions, so each source goes through
    // a second, silent ShaperBox that rewrites it in the installed version's form; the sound that
    // is playing isn't touched. Message thread only.
    class ChainWorkshop
    {
    public:
        // Uses modules from these entries only. No state if fewer than two modules could be used.
        RandomChain build (const Catalog&, const std::vector<int>& entries, host::PluginFormat, const ChainHabits&,
                           Wildness, juce::Random&, const juce::String& name = "Random chain");

    private:
        host::HostedShaperBox box;
        juce::MemoryBlock blank;
    };

    juce::String moduleName (const juce::String& stateId);   // "dynamics" -> "Compressor"
}
