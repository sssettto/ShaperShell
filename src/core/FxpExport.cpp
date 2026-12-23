#include "FxpExport.h"
#include "Naming.h"
#if JUCE_MAC
 #include <CoreFoundation/CoreFoundation.h>
#endif

namespace shapershell
{
namespace
{
    void putBE (juce::MemoryOutputStream& out, juce::uint32 v) { out.writeIntBigEndian ((int) v); }

    juce::File uniqueChild (const juce::File& dir, const juce::String& base, const juce::String& ext)
    {
        auto f = dir.getChildFile (base + ext);
        for (int n = 2; f.exists(); ++n)
            f = dir.getChildFile (base + " " + juce::String (n) + ext);
        return f;
    }
}

juce::MemoryBlock makeFxp (const juce::MemoryBlock& blob, juce::uint32 fxVersion)
{
    juce::MemoryOutputStream out;
    const auto chunkSize = (juce::uint32) blob.getSize();
    const juce::uint32 total = 4 + 4 + 4 + 4 + 4 + 4 + 4 + 128 + 4 + chunkSize;   // everything incl. magic+size
    out.write ("CcnK", 4);
    putBE (out, total - 8);
    out.write ("FBCh", 4);
    putBE (out, 1);            // format version
    out.write ("CGL3", 4);     // ShaperBox 3's plugin id
    putBE (out, fxVersion);
    putBE (out, 1);            // numPrograms
    out.writeRepeatedByte (0, 128);
    putBE (out, chunkSize);
    out.write (blob.getData(), blob.getSize());
    return out.getMemoryBlock();
}

juce::uint32 fxVersionFromString (const juce::String& version)
{
    juce::StringArray parts;
    parts.addTokens (version.trim(), ".", {});
    juce::uint32 v = 0;
    for (int i = 0; i < 3; ++i)
        v = (v << 8) | (juce::uint32) juce::jlimit (0, 255, parts[i].getIntValue());
    return version.trim().isEmpty() ? 0u : v;
}

juce::uint32 shaperBoxFxVersion (const juce::File& componentBundle)
{
   #if ! JUCE_MAC
    auto binary = componentBundle;   // a VST3 is a file, or a folder holding one
    if (binary.isDirectory())
        binary = binary.findChildFiles (juce::File::findFiles, true, "*.vst3").getFirst();
    return binary.existsAsFile() ? fxVersionFromString (binary.getVersion()) : 0;
   #else
    auto plist = componentBundle.getChildFile ("Contents/Info.plist");
    juce::MemoryBlock data;
    if (! plist.loadFileAsData (data)) return 0;
    auto cfData = CFDataCreate (nullptr, (const UInt8*) data.getData(), (CFIndex) data.getSize());
    auto dict = (CFDictionaryRef) CFPropertyListCreateWithData (nullptr, cfData, kCFPropertyListImmutable, nullptr, nullptr);
    CFRelease (cfData);
    juce::uint32 v = 0;
    if (dict != nullptr && CFGetTypeID (dict) == CFDictionaryGetTypeID())
        if (auto s = (CFStringRef) CFDictionaryGetValue (dict, CFSTR ("CFBundleShortVersionString"));
            s != nullptr && CFGetTypeID (s) == CFStringGetTypeID())
            v = fxVersionFromString (juce::String::fromCFString (s));
    if (dict != nullptr) CFRelease (dict);
    return v;
   #endif
}

juce::File exportBank (const BankLibrary& lib, const juce::String& bankId,
                       const juce::File& destParent, juce::uint32 fxVersion,
                       juce::StringArray* failed)
{
    juce::String bankName;
    for (auto& b : lib.banks())
        if (b.id == bankId) bankName = b.displayName;
    if (bankName.isEmpty()) return {};

    if (! destParent.createDirectory()) return {};
    auto folder = uniqueChild (destParent, safeFileName (bankName), {});
    if (! folder.createDirectory()) return {};

    for (auto& p : lib.presets (bankId))
    {
        juce::MemoryBlock blob;
        const bool read = p.file.loadFileAsData (blob);
        auto fxp = makeFxp (blob, fxVersion);
        auto out = uniqueChild (folder, safeFileName (p.name), ".fxp");
        if ((! read || ! out.replaceWithData (fxp.getData(), fxp.getSize())) && failed != nullptr) failed->add (p.name);
    }
    return folder;
}
}
