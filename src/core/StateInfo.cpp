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

namespace shapershell
{
namespace
{
    juce::ValueTree field (const juce::ValueTree& parent, const juce::String& id)
    {
        return parent.getChildWithProperty ("id", id);
    }

    // Group 0 is the preset's own nine user wave slots. A shape linked to one reloads its points
    // from that slot, so unlink it (-1) to keep the copy stored in the module.
    void unlinkUserWaves (juce::ValueTree node)
    {
        if (node["id"].toString() == "selectedWaveButton" && (int) field (node, "group").getProperty ("value", -1) == 0)
        {
            field (node, "group").setProperty ("value", -1, nullptr);
            field (node, "localIndex").setProperty ("value", 0, nullptr);
        }
        for (auto child : node) unlinkUserWaves (child);
    }

    // Slot numbers index the module states, including hidden modules, in storage order.
    std::vector<juce::ValueTree> moduleStates (const juce::ValueTree& root)
    {
        std::vector<juce::ValueTree> states;
        for (auto node : root)
            if (field (node, "VISIBLE").isValid()) states.push_back (node);
        return states;
    }
}

static juce::StringArray modulesInOrder (const juce::MemoryBlock& blob, bool onlyActive)
{
    auto root = decode (blob);
    auto states = moduleStates (root);
    juce::StringArray order;
    for (auto slot : field (root, "moduleSlots"))
    {
        const auto index = (size_t) (int) slot.getProperty ("value", -1);
        if (index >= states.size()) return {};
        const auto& node = states[index];
        if ((bool) field (node, "VISIBLE")["value"] && (! onlyActive || (bool) field (node, "on")["value"]))
            order.add (node["id"].toString());
    }
    return order;
}

juce::StringArray chainOrder (const juce::MemoryBlock& blob) { return modulesInOrder (blob, false); }
juce::StringArray activeModules (const juce::MemoryBlock& blob) { return modulesInOrder (blob, true); }

juce::MemoryBlock assembleChain (const juce::MemoryBlock& blank, const std::vector<ChainPart>& parts,
                                 const juce::String& name)
{
    auto root = decode (blank);
    auto states = moduleStates (root);
    auto slots = field (root, "moduleSlots");
    auto selected = field (root, "selectedSection");
    if (! root.hasType ("PluginState") || parts.empty() || states.empty()
        || slots.getNumChildren() != (int) states.size() || ! field (selected, "shaperId").isValid()) return {};

    std::vector<int> order;
    for (const auto& part : parts)
    {
        auto donor = decode (part.state);
        auto module = field (donor, part.module);
        auto target = field (root, part.module);
        auto it = std::find (states.begin(), states.end(), target);
        if (it == states.end() || donor["version"] != root["version"] || module.getType() != target.getType()
            || ! (bool) field (module, "VISIBLE")["value"]) return {};
        const int index = (int) (it - states.begin());
        if (std::find (order.begin(), order.end(), index) != order.end()) return {};
        order.push_back (index);
        target.copyPropertiesAndChildrenFrom (module, nullptr);
        unlinkUserWaves (target);
        field (target, "on").setProperty ("value", true, nullptr);
    }
    for (int i = 0; i < (int) states.size(); ++i)
        if (std::find (order.begin(), order.end(), i) == order.end())
        {
            field (states[(size_t) i], "VISIBLE").setProperty ("value", false, nullptr);
            order.push_back (i);
        }
    for (int i = 0; i < slots.getNumChildren(); ++i)
        slots.getChild (i).setProperty ("value", order[(size_t) i], nullptr);
    field (selected, "shaperId").setProperty ("value", order.front(), nullptr);
    root.removeProperty ("ProgramTag", nullptr);
    root.setProperty ("ProgramName", name, nullptr);
    juce::MemoryOutputStream out;
    out.write ("#zip#", 6);
    {
        juce::GZIPCompressorOutputStream compressed (out);
        root.writeToStream (compressed);
    }
    return out.getMemoryBlock();
}
}
