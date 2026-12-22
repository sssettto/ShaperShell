#include "RandomPicker.h"

namespace shapershell
{
RandomPicker::RandomPicker (juce::int64 seed) : rng (seed) {}

void RandomPicker::setList (juce::StringArray listedKeys)
{
    keys = std::move (listedKeys);
    uniqueRows.clear();
    remaining.clear();
    std::set<juce::String> seen;
    for (int row = 0; row < keys.size(); ++row)
    {
        if (! seen.insert (keys[row]).second) continue;
        uniqueRows.push_back (row);
        if (! heard.count (keys[row])) remaining.push_back (row);
    }
}

int RandomPicker::choose (const juce::String& current)
{
    if (uniqueRows.empty()) return -1;
    if (remaining.empty())
    {
        // Completing a filtered list shouldn't clear progress for unrelated presets.
        for (auto row : uniqueRows) heard.erase (keys[row]);
        remaining = uniqueRows;
    }

    // Count the sound already playing when starting a shuffle. At later cycle
    // boundaries it remains eligible, just never as the first draw.
    if (recent.isEmpty() && remaining.size() > 1 && current.isNotEmpty())
        for (auto row : uniqueRows)
            if (keys[row] == current) { accept (row); break; }

    // Start at a random slot. Across a cycle boundary prefer keys outside
    // the recent window, falling back to the least recent available sound.
    const int n = (int) remaining.size();
    const int start = rng.nextInt (n);
    // Leave room for a different ordering on each pass through a small bank.
    const int window = juce::jlimit (1, 10, (int) uniqueRows.size() / 2);
    const int cutoff = juce::jmax (0, recent.size() - window);
    int best = -1, bestRank = recent.size() + 2;
    for (int i = 0; i < n; ++i)
    {
        const int row = remaining[(size_t) ((start + i) % n)];
        const int rank = keys[row] == current ? recent.size() + 1 : recent.indexOf (keys[row]);
        if (rank < cutoff) return row;
        if (rank < bestRank) { best = row; bestRank = rank; }
    }
    return best;
}

void RandomPicker::accept (int row)
{
    const auto it = std::find (remaining.begin(), remaining.end(), row);
    if (it == remaining.end()) return;
    *it = remaining.back();
    remaining.pop_back();
    heard.insert (keys[row]);
    recent.removeString (keys[row]);
    recent.add (keys[row]);
    if (recent.size() > 10) recent.remove (0);
}
}
