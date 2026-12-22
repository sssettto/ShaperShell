#pragma once
#include <juce_core/juce_core.h>
#include <set>

namespace shapershell
{
    class RandomPicker
    {
    public:
        explicit RandomPicker (juce::int64 seed = juce::Time::currentTimeMillis());
        void setList (juce::StringArray keys);
        // Choose a row, then consume it only if the preset actually loaded.
        int choose (const juce::String& current = {});
        void accept (int row);

    private:
        juce::Random rng;
        juce::StringArray keys, recent;
        std::set<juce::String> heard;
        std::vector<int> uniqueRows, remaining;
    };
}
