#include "StateExtract.h"
#include <zlib.h>
#if JUCE_MAC
 #include <CoreFoundation/CoreFoundation.h>
#endif

namespace shapershell
{
namespace
{
    constexpr char kMagic[] = { '#', 'z', 'i', 'p', '#', 0 };

    // Length of the complete zlib stream starting at p, or 0 if it is invalid or truncated.
    size_t zlibStreamLength (const unsigned char* p, size_t available)
    {
        z_stream z {};
        if (inflateInit (&z) != Z_OK) return 0;
        z.next_in = const_cast<unsigned char*> (p);
        z.avail_in = (uInt) juce::jmin<size_t> (available, std::numeric_limits<uInt>::max());
        unsigned char sink[16384];
        int rc = Z_OK;
        while (rc == Z_OK)
        {
            z.next_out = sink;
            z.avail_out = sizeof (sink);
            rc = inflate (&z, Z_NO_FLUSH);
        }
        const size_t consumed = (size_t) z.total_in;
        inflateEnd (&z);
        return rc == Z_STREAM_END ? consumed : 0;
    }
}

PresetFormat detectFormat (const juce::File& f)
{
    auto ext = f.getFileExtension().toLowerCase();
    if (ext == ".fst") return PresetFormat::Fst;
    if (ext == ".fxp") return PresetFormat::Fxp;
    if (ext == ".vstpreset") return PresetFormat::VstPreset;
    if (ext == ".aupreset") return PresetFormat::AuPreset;
    return PresetFormat::Unknown;
}

namespace
{
    std::optional<juce::MemoryBlock> scanForState (const juce::MemoryBlock& data);

   #if JUCE_MAC
    // Every <data> value in a property list, depth first, in dictionary/array order.
    void collectData (CFTypeRef v, std::vector<juce::MemoryBlock>& out)
    {
        if (v == nullptr) return;
        auto t = CFGetTypeID (v);
        if (t == CFDataGetTypeID())
            out.emplace_back (CFDataGetBytePtr ((CFDataRef) v), (size_t) CFDataGetLength ((CFDataRef) v));
        else if (t == CFDictionaryGetTypeID())
        {
            auto d = (CFDictionaryRef) v;
            std::vector<const void*> keys ((size_t) CFDictionaryGetCount (d)), vals (keys.size());
            CFDictionaryGetKeysAndValues (d, keys.data(), vals.data());
            for (auto x : vals) collectData (x, out);
        }
        else if (t == CFArrayGetTypeID())
            for (CFIndex i = 0; i < CFArrayGetCount ((CFArrayRef) v); ++i)
                collectData (CFArrayGetValueAtIndex ((CFArrayRef) v, i), out);
    }

    // .aupreset: a property list whose ShaperBox state sits base64-encoded in a <data> value.
    std::optional<juce::MemoryBlock> stateFromPlist (const juce::MemoryBlock& file)
    {
        auto data = CFDataCreate (nullptr, (const UInt8*) file.getData(), (CFIndex) file.getSize());
        auto plist = CFPropertyListCreateWithData (nullptr, data, kCFPropertyListImmutable, nullptr, nullptr);
        CFRelease (data);
        if (plist == nullptr) return std::nullopt;
        std::vector<juce::MemoryBlock> blocks;
        collectData (plist, blocks);
        CFRelease (plist);
        for (auto& b : blocks)
            if (auto s = scanForState (b)) return s;
        return std::nullopt;
    }
   #else
    // Presets saved by hosts are XML property lists, so read their <data> values directly.
    std::optional<juce::MemoryBlock> stateFromXml (const juce::XmlElement& e)
    {
        if (e.hasTagName ("data"))
        {
            juce::MemoryOutputStream bytes;
            if (juce::Base64::convertFromBase64 (bytes, e.getAllSubText().removeCharacters (" \t\r\n")))
                if (auto s = scanForState (bytes.getMemoryBlock())) return s;
        }
        for (auto* child : e.getChildIterator())
            if (auto s = stateFromXml (*child)) return s;
        return std::nullopt;
    }

    std::optional<juce::MemoryBlock> stateFromPlist (const juce::MemoryBlock& file)
    {
        auto xml = juce::parseXML (file.toString());
        return xml != nullptr ? stateFromXml (*xml) : std::nullopt;
    }
   #endif
}

std::optional<juce::MemoryBlock> extractState (const juce::File& f)
{
    juce::MemoryBlock data;
    if (! f.loadFileAsData (data)) return std::nullopt;
    if (detectFormat (f) == PresetFormat::AuPreset)
        return stateFromPlist (data);
    return scanForState (data);
}

namespace
{
std::optional<juce::MemoryBlock> scanForState (const juce::MemoryBlock& data)
{
    auto* p = static_cast<const unsigned char*> (data.getData());
    const size_t size = data.getSize();
    for (size_t i = 0; i + sizeof (kMagic) <= size; ++i)
    {
        if (std::memcmp (p + i, kMagic, sizeof (kMagic)) != 0) continue;
        const size_t start = i + sizeof (kMagic);
        const size_t len = zlibStreamLength (p + start, size - start);
        if (len == 0) return std::nullopt;   // first state found is broken: same as the reference tool
        return juce::MemoryBlock (p + i, sizeof (kMagic) + len);
    }
    return std::nullopt;
}
}
}
