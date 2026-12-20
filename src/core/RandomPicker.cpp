#include "RandomPicker.h"

namespace shapershell
{
RandomPicker::RandomPicker (juce::int64 seed) : rng (seed) {}

int RandomPicker::pick (const juce::StringArray& listedKeys)
{
    const int n = listedKeys.size();
    if (n == 0) return -1;

    const int avoid = juce::jmin (10, n - 1);
    juce::StringArray recentPicks;
    for (int i = juce::jmax (0, history.size() - avoid); i < history.size(); ++i)
        recentPicks.add (history[i]);

    juce::Array<int> candidates;
    for (int i = 0; i < n; ++i)
        if (! recentPicks.contains (listedKeys[i])) candidates.add (i);
    if (candidates.isEmpty())   // e.g. the list repeats one key
        for (int i = 0; i < n; ++i) candidates.add (i);

    const int chosen = candidates[rng.nextInt (candidates.size())];
    history.add (listedKeys[chosen]);
    if (history.size() > 10) history.remove (0);
    return chosen;
}
}
