#include "Probe.h"

namespace sbprobe
{
std::unique_ptr<juce::AudioPluginInstance> loadShaperBox (Format f, juce::String& error)
{
    juce::PluginDescription d;
    if (! findShaperBox (f, d)) { error = "ShaperBox not found"; return {}; }
    juce::AudioPluginFormatManager fm;
    juce::addDefaultFormatsToManager (fm);
    auto inst = fm.createPluginInstance (d, 44100.0, 512, error);
    if (inst != nullptr)
    {
        inst->enableAllBuses();   // before prepareToPlay: VST3 ignores bus changes once prepared
        inst->prepareToPlay (44100.0, 512);
    }
    return inst;
}

int zipOffset (const juce::MemoryBlock& m)
{
    const char tag[] = { '#', 'z', 'i', 'p', '#', 0 };
    auto* p = static_cast<const char*> (m.getData());
    for (size_t i = 0; i + 6 <= m.getSize(); ++i)
        if (std::memcmp (p + i, tag, 6) == 0)
            return (int) i;
    return -1;
}

juce::ValueTree decodeState (const juce::MemoryBlock& m)
{
    auto off = zipOffset (m);
    if (off < 0) return {};
    juce::MemoryInputStream raw (static_cast<const char*> (m.getData()) + off + 6, m.getSize() - (size_t) off - 6, false);
    juce::GZIPDecompressorInputStream z (&raw, false, juce::GZIPDecompressorInputStream::zlibFormat);
    juce::MemoryBlock out;
    z.readIntoMemoryBlock (out);
    return juce::ValueTree::readFromData (out.getData(), out.getSize());
}

juce::String firstDifference (const juce::ValueTree& a, const juce::ValueTree& b,
                              const juce::StringArray& ignore, const juce::String& path)
{
    auto here = path + "/" + a.getType().toString();
    if (a.getType() != b.getType()) return here + " (type " + b.getType().toString() + ")";
    juce::StringArray names;
    for (int i = 0; i < a.getNumProperties(); ++i) names.addIfNotAlreadyThere (a.getPropertyName (i).toString());
    for (int i = 0; i < b.getNumProperties(); ++i) names.addIfNotAlreadyThere (b.getPropertyName (i).toString());
    for (auto& n : names)
    {
        if (ignore.contains (n)) continue;
        auto va = a.getProperty (n), vb = b.getProperty (n);
        if (! (va == vb) || a.hasProperty (n) != b.hasProperty (n))
            return here + "@" + n + " (" + va.toString() + " vs " + vb.toString() + ")";
    }
    if (a.getNumChildren() != b.getNumChildren())
        return here + " (children " + juce::String (a.getNumChildren()) + " vs " + juce::String (b.getNumChildren()) + ")";
    for (int i = 0; i < a.getNumChildren(); ++i)
    {
        auto d = firstDifference (a.getChild (i), b.getChild (i), ignore, here + "[" + juce::String (i) + "]");
        if (d.isNotEmpty()) return d;
    }
    return {};
}

juce::String firstMissing (const juce::ValueTree& src, const juce::ValueTree& got,
                           const juce::StringArray& ignoreProps, const juce::StringArray& ignoreTypes,
                           const juce::String& path)
{
    auto here = path + "/" + src.getType().toString();
    if (src.hasProperty ("id")) here << "(" << src.getProperty ("id").toString() << ")";
    for (int i = 0; i < src.getNumProperties(); ++i)
    {
        auto n = src.getPropertyName (i);
        if (ignoreProps.contains (n.toString())) continue;
        if (! got.hasProperty (n) || ! (got.getProperty (n) == src.getProperty (n)))
            return here + "@" + n.toString() + " (" + src.getProperty (n).toString() + " vs "
                   + (got.hasProperty (n) ? got.getProperty (n).toString() : juce::String ("missing")) + ")";
    }
    std::map<juce::String, int> seen;
    for (auto child : src)
    {
        if (ignoreTypes.contains (child.getType().toString())) continue;
        auto type = child.getType();
        auto idx = seen[type.toString()]++;
        juce::ValueTree match;
        if (child.hasProperty ("id"))
        {
            for (auto g : got)
                if (g.getType() == type && g.getProperty ("id") == child.getProperty ("id")) { match = g; break; }
        }
        else
        {
            int k = 0;
            for (auto g : got)
                if (g.getType() == type && k++ == idx) { match = g; break; }
        }
        if (! match.isValid()) return here + "/" + type.toString() + " missing";
        auto d = firstMissing (child, match, ignoreProps, ignoreTypes, here);
        if (d.isNotEmpty()) return d;
    }
    return {};
}
}
