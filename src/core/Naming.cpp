#include "Naming.h"
#include <CoreFoundation/CoreFoundation.h>
#include <regex>

namespace shapershell
{
juce::String toNFC (const juce::String& s)
{
    auto cf = s.toCFString();
    auto m = CFStringCreateMutableCopy (nullptr, 0, cf);
    CFStringNormalize (m, kCFStringNormalizationFormC);
    auto out = juce::String::fromCFString (m);
    CFRelease (m);
    CFRelease (cf);
    return out;
}

juce::String cleanBankName (const juce::String& folderName)
{
    const auto raw = toNFC (folderName).trim();
    std::string s = raw.toStdString();
    const auto icase = std::regex::icase;
    s = std::regex_replace (s, std::regex (R"(\(@[^)]*\))"), " ");                           // (@handle)
    s = std::regex_replace (s, std::regex (R"(\b(shaperbox\s*3|shaperbox|sh3|bank|presets?)\b)", icase), " ");
    s = std::regex_replace (s, std::regex (R"(^[!#\s]+)"), "");                              // leading ! # runs
    s = std::regex_replace (s, std::regex (R"(\s+)"), " ");
    auto cleaned = juce::String::fromUTF8 (s.c_str()).trimCharactersAtStart (" -_").trimCharactersAtEnd (" -_");
    return cleaned.isEmpty() ? raw : cleaned;
}

juce::String cleanPresetName (const juce::String& fileStem)
{
    auto s = toNFC (fileStem).trim();
    if (s.startsWithIgnoreCase ("[SHAPERBOX]"))
        s = s.substring (11).trim();
    return s;
}
juce::String safeFileName (const juce::String& name)
{
    juce::String s;
    for (auto c : toNFC (name))
        s << ((c == '/' || c == ':' || c == '\\' || c < 32) ? juce::juce_wchar ('_') : c);
    s = s.trim().trimCharactersAtStart (".");
    if (s.isEmpty()) s = "untitled";
    return s.substring (0, 120);
}
}
