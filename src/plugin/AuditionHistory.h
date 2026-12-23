#pragma once
#include <juce_core/juce_core.h>

namespace shapershell
{
// Session-only, owned by the processor and accessed on the message thread.
struct AuditionHistory
{
    // What the curved arrows step through. A chain isn't saved anywhere else, so its sound
    // is kept here; a preset is found again by its id.
    struct Audition
    {
        juce::String id, savedAs;
        juce::MemoryBlock chain;
        juce::String recipe, name;   // a chain's
        bool browsed = false;   // chosen from the list, kept so a chain isn't lost
        bool is (const juce::String& current) const { return id == current || (savedAs.isNotEmpty() && savedAs == current); }
    };
    std::vector<Audition> auditions;
    int auditionIndex = -1;
    unsigned restored = 0;
};
}
