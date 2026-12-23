#include "Naming.h"
#if JUCE_WINDOWS
 #define NOMINMAX
 #include <windows.h>
#else
 #include <CoreFoundation/CoreFoundation.h>
#endif
#include <regex>

namespace shapershell
{
juce::String toNFC (const juce::String& s)
{
   #if JUCE_WINDOWS
    if (s.isEmpty()) return s;
    const auto* in = s.toWideCharPointer();
    for (int size = NormalizeString (NormalizationC, in, -1, nullptr, 0); size > 0;)
    {
        std::vector<wchar_t> out ((size_t) size + 1, 0);
        const int written = NormalizeString (NormalizationC, in, -1, out.data(), size);
        if (written > 0) return juce::String (out.data());
        if (GetLastError() != ERROR_INSUFFICIENT_BUFFER) break;
        size = -written;
    }
    return s;   // not valid Unicode: leave it alone
   #else
    auto cf = s.toCFString();
    auto m = CFStringCreateMutableCopy (nullptr, 0, cf);
    CFStringNormalize (m, kCFStringNormalizationFormC);
    auto out = juce::String::fromCFString (m);
    CFRelease (m);
    CFRelease (cf);
    return out;
   #endif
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
juce::String safeFileName (const juce::String& name, bool forWindows)
{
    juce::String s;
    for (auto c : toNFC (name))
        s << ((c == '/' || c == ':' || c == '\\' || c < 32 || (forWindows && juce::String ("*?\"<>|").containsChar (c)))
                  ? juce::juce_wchar ('_') : c);
    s = s.trim().trimCharactersAtStart (".");
    if (s.isEmpty()) s = "untitled";
    s = s.substring (0, 120);
    if (forWindows)
    {
        // Windows drops dots and spaces at the end, and keeps some names for devices.
        s = s.trimCharactersAtEnd (". ");
        if (s.isEmpty()) s = "untitled";
        const auto stem = s.upToFirstOccurrenceOf (".", false, false).trim().toUpperCase();
        const bool numbered = stem.length() == 4 && (stem.startsWith ("COM") || stem.startsWith ("LPT"))
                              && stem.getLastCharacter() >= '1' && stem.getLastCharacter() <= '9';
        if (numbered || juce::StringArray { "CON", "PRN", "AUX", "NUL" }.contains (stem)) s = "_" + s;
    }
    return s;
}
}
