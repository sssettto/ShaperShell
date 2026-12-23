#include "StateWrap.h"
#if JUCE_MAC
 #include <CoreFoundation/CoreFoundation.h>
#endif

namespace shapershell::host
{
namespace
{
    constexpr const char* kPrivateId = "JUCEPrivateData";

   #if JUCE_MAC
    constexpr const char* kJuceStateKey = "jucePluginState";

    template <typename T> struct CF
    {
        T ref = nullptr;
        explicit CF (T r) : ref (r) {}
        ~CF() { if (ref != nullptr) CFRelease (ref); }
        CF (const CF&) = delete;
    };

    CFMutableDictionaryRef readPlist (const juce::MemoryBlock& m)
    {
        CF<CFDataRef> data (CFDataCreate (nullptr, (const UInt8*) m.getData(), (CFIndex) m.getSize()));
        auto pl = CFPropertyListCreateWithData (nullptr, data.ref, kCFPropertyListMutableContainersAndLeaves, nullptr, nullptr);
        if (pl != nullptr && CFGetTypeID (pl) != CFDictionaryGetTypeID()) { CFRelease (pl); return nullptr; }
        return (CFMutableDictionaryRef) pl;
    }

    juce::MemoryBlock fromCFData (CFDataRef d)
    {
        if (d == nullptr) return {};
        return juce::MemoryBlock (CFDataGetBytePtr (d), (size_t) CFDataGetLength (d));
    }

   #endif

    // Length of the JUCE private-data trailer at the end of a VST3 component state, 0 if none.
    size_t trailerLength (const juce::MemoryBlock& comp)
    {
        const auto idLen = std::strlen (kPrivateId);
        const auto size = comp.getSize();
        if (size < idLen + 2 * sizeof (juce::int64)) return 0;
        auto* p = static_cast<const char*> (comp.getData());
        if (std::memcmp (p + size - idLen, kPrivateId, idLen) != 0) return 0;
        juce::uint64 priv = 0;
        std::memcpy (&priv, p + size - idLen - sizeof (juce::uint64), sizeof (priv));
        priv = juce::ByteOrder::swapIfBigEndian (priv);
        const auto framing = idLen + 2 * sizeof (juce::uint64);
        if (priv > size - framing) return 0;
        return (size_t) priv + framing;
    }
}

#if JUCE_MAC
juce::MemoryBlock auPluginState (const juce::MemoryBlock& plist)
{
    auto dict = readPlist (plist);
    if (dict == nullptr) return {};
    CF<CFMutableDictionaryRef> owner (dict);
    CF<CFStringRef> key (CFStringCreateWithCString (nullptr, kJuceStateKey, kCFStringEncodingUTF8));
    auto v = CFDictionaryGetValue (dict, key.ref);
    return (v != nullptr && CFGetTypeID (v) == CFDataGetTypeID()) ? fromCFData ((CFDataRef) v) : juce::MemoryBlock();
}

juce::StringArray auKeys (const juce::MemoryBlock& plist)
{
    juce::StringArray out;
    auto dict = readPlist (plist);
    if (dict == nullptr) return out;
    CF<CFMutableDictionaryRef> owner (dict);
    auto n = CFDictionaryGetCount (dict);
    std::vector<const void*> keys ((size_t) n);
    CFDictionaryGetKeysAndValues (dict, keys.data(), nullptr);
    for (auto k : keys)
        out.add (juce::String::fromCFString ((CFStringRef) k));
    out.sort (false);
    return out;
}

#else   // Audio Units only exist on Apple's systems
juce::MemoryBlock auPluginState (const juce::MemoryBlock&) { return {}; }
juce::StringArray auKeys (const juce::MemoryBlock&) { return {}; }
#endif

juce::MemoryBlock vst3ComponentState (const juce::MemoryBlock& hostState)
{
    auto xml = juce::AudioProcessor::getXmlFromBinary (hostState.getData(), (int) hostState.getSize());
    if (xml == nullptr) return {};
    auto* comp = xml->getChildByName ("IComponent");
    if (comp == nullptr) return {};
    juce::MemoryBlock m;
    if (! m.fromBase64Encoding (comp->getAllSubText().trim())) return {};
    return m;
}

juce::MemoryBlock wrapForShaperBox (const juce::MemoryBlock& blob, PluginFormat f, const juce::MemoryBlock& current)
{
    if (f == PluginFormat::AU)
    {
       #if JUCE_MAC
        auto dict = readPlist (current);
        if (dict == nullptr) return {};
        CF<CFMutableDictionaryRef> owner (dict);
        CF<CFStringRef> key (CFStringCreateWithCString (nullptr, kJuceStateKey, kCFStringEncodingUTF8));
        CF<CFDataRef> value (CFDataCreate (nullptr, (const UInt8*) blob.getData(), (CFIndex) blob.getSize()));
        CFDictionarySetValue (dict, key.ref, value.ref);
        CF<CFDataRef> out (CFPropertyListCreateData (nullptr, dict, kCFPropertyListBinaryFormat_v1_0, 0, nullptr));
        return fromCFData (out.ref);
       #else
        return {};
       #endif
    }

    auto xml = juce::AudioProcessor::getXmlFromBinary (current.getData(), (int) current.getSize());
    if (xml == nullptr || xml->getChildByName ("IComponent") == nullptr) return {};
    auto oldComp = vst3ComponentState (current);
    auto trailer = trailerLength (oldComp);
    juce::MemoryBlock comp (blob);
    comp.append (static_cast<const char*> (oldComp.getData()) + oldComp.getSize() - trailer, trailer);
    auto* c = xml->getChildByName ("IComponent");
    c->deleteAllTextElements();
    c->addTextElement (comp.toBase64Encoding());
    juce::MemoryBlock out;
    juce::AudioProcessor::copyXmlToBinary (*xml, out);
    return out;
}

juce::MemoryBlock unwrapFromShaperBox (const juce::MemoryBlock& hostState, PluginFormat f)
{
    if (f == PluginFormat::AU) return auPluginState (hostState);
    auto comp = vst3ComponentState (hostState);
    auto t = trailerLength (comp);
    return comp.isEmpty() ? comp : juce::MemoryBlock (comp.getData(), comp.getSize() - t);
}
}
