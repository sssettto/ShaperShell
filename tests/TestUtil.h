#pragma once
#include <juce_core/juce_core.h>
#include <juce_cryptography/juce_cryptography.h>

namespace testutil
{
    inline juce::File fixtures() { return juce::File (SHAPERSHELL_FIXTURES); }

    inline juce::String md5 (const juce::MemoryBlock& m)
    {
        return juce::MD5 (m.getData(), m.getSize()).toHexString();
    }

    // golden.csv rows: relative path -> md5 (or "NONE")
    inline std::map<juce::String, juce::String> readGolden (const juce::File& csv)
    {
        std::map<juce::String, juce::String> out;
        juce::StringArray lines;
        lines.addLines (csv.loadFileAsString());
        for (auto& l : lines)
        {
            if (l.trim().isEmpty()) continue;
            auto comma = l.lastIndexOfChar (',');
            auto path = l.substring (0, comma);
            if (path.startsWithChar ('"') && path.endsWithChar ('"'))
                path = path.substring (1, path.length() - 1).replace ("\"\"", "\"");
            out[path] = l.substring (comma + 1).trim();
        }
        return out;
    }

    // A fresh empty folder under the system temp dir, removed by the destructor.
    struct TempDir
    {
        juce::File dir = juce::File::getSpecialLocation (juce::File::tempDirectory)
                             .getChildFile ("shapershell-test-" + juce::Uuid().toString());
        TempDir() { dir.createDirectory(); }
        ~TempDir() { dir.deleteRecursively(); }
    };
}
