#include "StateInfo.h"
#include <juce_data_structures/juce_data_structures.h>

namespace shapershell
{
    static juce::ValueTree decode (const juce::MemoryBlock& blob)
    {
        if (blob.getSize() < 7 || std::memcmp (blob.getData(), "#zip#\0", 6) != 0) return {};
        juce::MemoryInputStream raw (static_cast<const char*> (blob.getData()) + 6, blob.getSize() - 6, false);
        juce::GZIPDecompressorInputStream z (&raw, false, juce::GZIPDecompressorInputStream::zlibFormat);
        juce::MemoryBlock out;
        z.readIntoMemoryBlock (out);
        return juce::ValueTree::readFromData (out.getData(), out.getSize());
    }

bool sameSound (const juce::MemoryBlock& a, const juce::MemoryBlock& b)
{
    auto first = decode (a);
    auto second = decode (b);
    if (first.getType().toString() != "PluginState" || second.getType() != first.getType()) return false;
    first.removeProperty ("timestamp", nullptr);
    second.removeProperty ("timestamp", nullptr);
    return first.isEquivalentTo (second);
}

juce::StringArray visibleModules (const juce::MemoryBlock& blob)
{
    juce::StringArray out;
    auto root = decode (blob);
    if (root.getType().toString() != "PluginState") return out;
    static const juce::StringArray notModules { "PluginStateMetaData", "MidiState", "AudioTriggerState" };
    for (auto module : root)
    {
        auto type = module.getType().toString();
        if (! type.endsWith ("State") || notModules.contains (type)) continue;
        bool visible = false;
        for (auto flag : module)
            if (flag.getProperty ("id").toString() == "VISIBLE")
                visible = (bool) flag.getProperty ("value");
        if (! visible) continue;
        auto id = module.getProperty ("id").toString();
        out.add (id == "dynamics" ? juce::String ("compressor") : id);
    }
    if (auto i = out.indexOf ("time"); i > 0)
        out.move (i, 0);
    return out;
}
}
