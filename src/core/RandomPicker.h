#pragma once
#include <juce_core/juce_core.h>

namespace shapershell
{
    // Picks a random preset from a list, avoiding the last min(10, size-1) keys it picked.
    class RandomPicker
    {
    public:
        explicit RandomPicker (juce::int64 seed = juce::Time::currentTimeMillis());
        int pick (const juce::StringArray& listedKeys);   // index into listedKeys, -1 if empty

    private:
        juce::Random rng;
        juce::StringArray history;   // most recent last
    };
}
