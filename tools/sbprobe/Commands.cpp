#include "Commands.h"

namespace sbprobe
{
bool findShaperBox (Format f, juce::PluginDescription& out)
{
    juce::OwnedArray<juce::PluginDescription> found;
    if (f == Format::AU)
    {
        juce::AudioUnitPluginFormat au;
        for (auto& id : au.searchPathsForPlugins ({}, false, false))
        {
            juce::OwnedArray<juce::PluginDescription> one;
            if (id.containsIgnoreCase ("Cabl"))
                au.findAllTypesForFile (one, id);
            for (auto* d : one)
                if (d->name.containsIgnoreCase (kAuName) && d->manufacturerName.containsIgnoreCase ("Cableguys"))
                    found.add (new juce::PluginDescription (*d));
        }
    }
    else
    {
        juce::VST3PluginFormat vst3;
        vst3.findAllTypesForFile (found, kVst3Path);
    }
    if (found.isEmpty()) return false;
    out = *found[0];
    return true;
}

static int list()
{
    int n = 0;
    for (auto f : { Format::AU, Format::VST3 })
    {
        juce::PluginDescription d;
        if (findShaperBox (f, d))
        {
            std::cout << d.pluginFormatName << "\t" << d.manufacturerName << ": " << d.name
                      << "\t" << d.version << "\t" << d.fileOrIdentifier << "\n";
            ++n;
        }
    }
    return n == 2 ? 0 : 1;
}

juce::StringArray commandNames() { return { "list" }; }

int run (const juce::String& command, const juce::StringArray&)
{
    if (command == "list") return list();
    std::cerr << "unknown command: " << command << "\n";
    return 2;
}
}
