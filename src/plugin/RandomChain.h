#pragma once
#include "host/HostedShaperBox.h"
#include "core/Catalog.h"
#include "core/ChainPlan.h"
#include "core/StateInfo.h"

namespace shapershell
{
    struct RandomChain
    {
        juce::MemoryBlock state;     // a raw "#zip#" preset
        juce::StringArray recipe;    // chain order: "Time \u00b7 BIOSPHERE / ASPEN"
    };

    // A draft alternates between worker-side file/ValueTree work and one message-thread
    // conversion per donor. The synchronous probe uses these same steps.
    struct ChainDraft
    {
        ChainPlan plan;
        juce::MemoryBlock donor, normalised, blank;
        RandomChain result;
        bool advance (const Catalog&, ChainCache* cache = nullptr);
        void finish (const ChainHabits&, Wildness, juce::Random&, const juce::String& name);

    private:
        size_t slot = 0, candidate = 0;
        std::map<juce::String, std::pair<ChainPart, juce::String>> found;
    };

    // Builds random chains. Presets come from many ShaperBox versions, so each source goes through
    // a second, silent ShaperBox that rewrites it in the installed version's form; the sound that
    // is playing isn't touched. Message thread only.
    class ChainWorkshop
    {
    public:
        bool convert (ChainDraft&, host::PluginFormat);
        // Uses modules from these entries only. No state if fewer than two modules could be used.
        RandomChain build (const Catalog&, const std::vector<int>& entries, host::PluginFormat, const ChainHabits&,
                           Wildness, juce::Random&, const juce::String& name = "Random chain");

    private:
        host::HostedShaperBox box;
        juce::MemoryBlock blank;
    };

    juce::String moduleName (const juce::String& stateId);   // "dynamics" -> "Compressor"
}
