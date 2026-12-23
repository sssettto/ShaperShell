#include "ChainHabits.h"
#include "StateInfo.h"
#include <cmath>
#include <mutex>

namespace shapershell
{
namespace
{
    // Applied to every weight. 1 draws in the banks' own proportions; above 1 favours their habits
    // even more; 0 makes everything equal.
    double strength (Wildness w)
    {
        switch (w)
        {
            case Wildness::Safe:     return 1.6;
            case Wildness::Balanced: return 1.0;
            case Wildness::Wild:     return 0.4;
            case Wildness::Chaotic:  break;
        }
        return 0.0;
    }

    int draw (const std::vector<double>& weights, double power, juce::Random& rng)
    {
        std::vector<double> w;
        double sum = 0;
        for (auto x : weights) { w.push_back (std::pow (x, power)); sum += w.back(); }
        auto at = rng.nextDouble() * sum;
        for (size_t i = 0; i < w.size(); ++i)
            if ((at -= w[i]) < 0) return (int) i;
        return (int) w.size() - 1;
    }

    int count (const auto& map, const auto& key)
    {
        const auto it = map.find (key);
        return it == map.end() ? 0 : it->second;
    }
}

const juce::StringArray& wildnessNames()
{
    static const juce::StringArray names { "Safe", "Balanced", "Wild", "Chaotic" };
    return names;
}

ChainCache::ChainCache (juce::File json) : file (std::move (json))
{
    const auto saved = juce::JSON::parse (file.loadFileAsString());
    if (auto* o = saved.getDynamicObject())
        for (const auto& [path, v] : o->getProperties())
            if (v["modules"].isString())
                items[path.toString()] = { (juce::int64) v["modified"],
                                           juce::StringArray::fromTokens (v["modules"].toString(), ",", {}) };
}

const juce::StringArray& ChainCache::modulesOf (const juce::File& preset)
{
    auto& item = items[preset.getFullPathName()];
    const auto modified = preset.getLastModificationTime().toMilliseconds();
    if (item.modified != modified)
    {
        juce::MemoryBlock state;
        item = { modified, preset.loadFileAsData (state) ? activeModules (state) : juce::StringArray() };
        item.modules.removeString ("oscilloscope");
        dirty.insert (preset.getFullPathName());
    }
    return item.modules;
}

void ChainCache::save()
{
    if (dirty.empty() || file == juce::File()) return;
    // Instances can open the same cache before either has finished its scan.
    static std::mutex writers;
    const std::lock_guard<std::mutex> local (writers);
    juce::InterProcessLock lock ("ShaperShellChains-" + juce::String::toHexString (file.getFullPathName().hashCode64()));
    if (! lock.enter (1000)) return; // leave dirty entries queued for the next scan
    ChainCache merged (file);
    for (const auto& path : dirty)
        if (juce::File (path).getLastModificationTime().toMilliseconds() == items[path].modified)
            merged.items[path] = items[path];
    juce::DynamicObject::Ptr o (new juce::DynamicObject());
    for (const auto& [path, item] : merged.items)
    {
        if (! juce::File (path).existsAsFile()) continue;
        auto* v = new juce::DynamicObject();
        v->setProperty ("modified", item.modified);
        v->setProperty ("modules", item.modules.joinIntoString (","));
        o->setProperty (path, juce::var (v));
    }
    file.getParentDirectory().createDirectory();
    if (file.replaceWithText (juce::JSON::toString (juce::var (o.get()), true)))
        dirty.clear();
    lock.exit();
}

void ChainHabits::learn (const juce::StringArray& chain)
{
    if (chain.isEmpty()) return;
    ++total;
    ++lengths[chain.size()];
    for (int i = 0; i < chain.size(); ++i)
    {
        ++uses[chain[i]];
        for (int j = i + 1; j < chain.size(); ++j) ++before[{ chain[i], chain[j] }];
    }
}

// The small constants below stop a handful of presets from looking like a firm rule.
double ChainHabits::popularity (const juce::String& m) const
{
    const double p = (count (uses, m) + 1.0) / (total + 2.0);
    // Drawing several modules with this weight uses each about as often as the banks do.
    return -std::log (1.0 - p);
}

double ChainHabits::affinity (const juce::String& a, const juce::String& b) const
{
    const double together = count (before, Pair (a, b)) + count (before, Pair (b, a));
    const double byChance = total == 0 ? 0.0 : (double) count (uses, a) * count (uses, b) / total;
    return (together + 5.0) / (byChance + 5.0);
}

double ChainHabits::comesBefore (const juce::String& a, const juce::String& b) const
{
    const double ab = count (before, Pair (a, b)), ba = count (before, Pair (b, a));
    return (ab + 1.0) / (ab + ba + 2.0);
}

int ChainHabits::pickLength (Wildness w, juce::Random& rng) const
{
    std::vector<double> weights;
    for (int n = kShortest; n <= kLongest; ++n) weights.push_back (count (lengths, n) + 1.0);
    return kShortest + draw (weights, strength (w), rng);
}

juce::StringArray ChainHabits::pickModules (juce::StringArray available, int length, Wildness w, juce::Random& rng) const
{
    juce::StringArray picked;
    while (! available.isEmpty())
    {
        std::vector<double> weights;
        for (const auto& m : available)
        {
            double weight = popularity (m);
            for (int i = 0; i < juce::jmin (length, picked.size()); ++i) weight *= affinity (m, picked[i]);
            weights.push_back (weight);
        }
        const int i = draw (weights, strength (w), rng);
        picked.add (available[i]);
        available.remove (i);
    }
    return picked;
}

juce::StringArray ChainHabits::order (juce::StringArray modules, Wildness w, juce::Random& rng) const
{
    juce::StringArray chain;
    while (! modules.isEmpty())
    {
        std::vector<double> weights;   // how readily each one comes before all the others left
        for (const auto& m : modules)
        {
            double weight = 1;
            for (const auto& other : modules)
                if (other != m) weight *= comesBefore (m, other);
            weights.push_back (weight);
        }
        const int i = draw (weights, strength (w), rng);
        chain.add (modules[i]);
        modules.remove (i);
    }
    return chain;
}
}
