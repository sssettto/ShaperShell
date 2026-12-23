#pragma once
#include <juce_core/juce_core.h>
#include <map>
#include <set>
#include <vector>

namespace shapershell
{
    // How far a random chain strays from the way the user's banks build theirs.
    enum class Wildness { Safe, Balanced, Wild, Chaotic };
    const juce::StringArray& wildnessNames();   // in the enum's order

    // The active modules of each preset file, first to last, kept on disk so that only new and
    // changed presets are read again. Use from one thread.
    class ChainCache
    {
    public:
        explicit ChainCache (juce::File json);
        const juce::StringArray& modulesOf (const juce::File& preset);
        void save();   // does nothing if nothing changed

    private:
        struct Item { juce::int64 modified = 0; juce::StringArray modules; };
        juce::File file;
        std::map<juce::String, Item> items;
        std::set<juce::String> dirty;
    };

    // What a set of presets has in common: how long their chains are, which modules they use,
    // which go together, and which come first. Every choice is a weighted draw, and wildness
    // flattens the weights: at Chaotic all modules, orders and lengths are equally likely.
    class ChainHabits
    {
    public:
        static constexpr int kShortest = 2, kLongest = 6;

        void learn (const juce::StringArray& chain);   // module ids, first to last
        int chainsLearned() const { return total; }

        int pickLength (Wildness, juce::Random&) const;
        // All of the modules, the ones to use first: take as many as the chain needs.
        juce::StringArray pickModules (juce::StringArray available, int length, Wildness, juce::Random&) const;
        juce::StringArray order (juce::StringArray modules, Wildness, juce::Random&) const;

    private:
        double popularity (const juce::String&) const;
        double affinity (const juce::String&, const juce::String&) const;   // above 1: together more than by chance
        double comesBefore (const juce::String&, const juce::String&) const;

        using Pair = std::pair<juce::String, juce::String>;
        int total = 0;
        std::map<int, int> lengths;
        std::map<juce::String, int> uses;
        std::map<Pair, int> before;   // first module comes earlier in the chain than the second
    };
}
