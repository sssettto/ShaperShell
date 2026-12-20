#include "Commands.h"
#include "Probe.h"
#include "host/StateWrap.h"

static juce::File fileArg (const juce::String& p)
{
    return juce::File::getCurrentWorkingDirectory().getChildFile (p);
}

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

static bool parseFormat (const juce::String& s, Format& f)
{
    if (s == "au") { f = Format::AU; return true; }
    if (s == "vst3") { f = Format::VST3; return true; }
    std::cerr << "format must be au or vst3\n";
    return false;
}

static void dumpHead (const char* label, const juce::MemoryBlock& m)
{
    std::cout << label << " size " << m.getSize() << " #zip# at " << zipOffset (m) << " head ";
    auto* p = static_cast<const unsigned char*> (m.getData());
    for (size_t i = 0; i < juce::jmin<size_t> (16, m.getSize()); ++i)
        std::cout << juce::String::toHexString ((int) p[i]).paddedLeft ('0', 2) << ' ';
    std::cout << "\n";
}

// sbprobe getstate <au|vst3> <out>
static int getState (const juce::StringArray& a)
{
    Format f; if (a.size() < 2 || ! parseFormat (a[0], f)) return 2;
    juce::String err; auto sb = loadShaperBox (f, err);
    if (sb == nullptr) { std::cerr << "load failed: " << err << "\n"; return 1; }
    juce::MemoryBlock m; sb->getStateInformation (m);
    fileArg (a[1]).replaceWithData (m.getData(), m.getSize());
    dumpHead ("state", m);
    // Volatile properties: differ between two reads with no change in between.
    juce::MemoryBlock m2; sb->getStateInformation (m2);
    auto d = firstDifference (decodeState (m), decodeState (m2), {});
    std::cout << "two reads differ at: " << (d.isEmpty() ? juce::String ("(none)") : d) << "\n";
    return 0;
}

// sbprobe roundtrip <au|vst3> <blobfile>
static int roundTrip (const juce::StringArray& a)
{
    Format f; if (a.size() < 2 || ! parseFormat (a[0], f)) return 2;
    juce::MemoryBlock blob; fileArg (a[1]).loadFileAsData (blob);
    juce::String err; auto sb = loadShaperBox (f, err);
    if (sb == nullptr) { std::cerr << "load failed: " << err << "\n"; return 1; }
    auto hf = f == Format::AU ? shapershell::host::PluginFormat::AU : shapershell::host::PluginFormat::VST3;
    juce::MemoryBlock current; sb->getStateInformation (current);
    auto toSet = shapershell::host::wrapForShaperBox (blob, hf, current);
    if (toSet.isEmpty()) { std::cout << "WRAP FAILED\n"; return 1; }
    sb->setStateInformation (toSet.getData(), (int) toSet.getSize());
    juce::MemoryBlock back; sb->getStateInformation (back);
    auto src = decodeState (blob), got = decodeState (shapershell::host::unwrapFromShaperBox (back, hf));
    if (auto save = juce::SystemStats::getEnvironmentVariable ("SBPROBE_SAVE", {}); save.isNotEmpty())
    {
        auto raw = shapershell::host::unwrapFromShaperBox (back, hf);
        fileArg (save).replaceWithData (raw.getData(), raw.getSize());
    }
    if (! src.isValid() || ! got.isValid()) { std::cout << "DECODE FAILED\n"; return 1; }
    auto ignore = juce::StringArray { "timestamp" };
    if (juce::SystemStats::getEnvironmentVariable ("SBPROBE_IGNORE", {}).isNotEmpty())
        ignore.addTokens (juce::SystemStats::getEnvironmentVariable ("SBPROBE_IGNORE", {}), ",", {});
    juce::String d;
    if (juce::SystemStats::getEnvironmentVariable ("SBPROBE_SUBSET", {}).isNotEmpty())
    {
        juce::StringArray ignoreTypes { "PluginStateMetaData" };
        ignoreTypes.addTokens (juce::SystemStats::getEnvironmentVariable ("SBPROBE_IGNORE_TYPES", {}), ",", {});
        ignoreTypes.removeEmptyStrings();
        d = firstMissing (src, got, ignore, ignoreTypes);
    }
    else
        d = firstDifference (src, got, ignore);
    std::cout << (d.isEmpty() ? juce::String ("IDENTICAL") : "DIFFERENT at " + d) << "\n";
    return d.isEmpty() ? 0 : 1;
}

juce::StringArray commandNames() { return { "list", "getstate", "roundtrip" }; }

int run (const juce::String& command, const juce::StringArray& args)
{
    if (command == "list") return list();
    if (command == "getstate") return getState (args);
    if (command == "roundtrip") return roundTrip (args);
    std::cerr << "unknown command: " << command << "\n";
    return 2;
}
}
