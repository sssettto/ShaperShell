#pragma once
#include <catch2/catch_test_macros.hpp>
#include <juce_core/juce_core.h>
#include <juce_cryptography/juce_cryptography.h>
#include <juce_data_structures/juce_data_structures.h>

namespace testutil
{
    inline juce::File fixtures() { return juce::File (SHAPERSHELL_FIXTURES); }

    // Presets from paid banks, kept out of the public repo (tests/fixtures/private is
    // git-ignored). A test that needs them is skipped where they aren't present.
    inline juce::File bankFixtures()
    {
        auto d = fixtures().getChildFile ("private");
        if (! d.getChildFile ("golden.csv").existsAsFile())
            SKIP ("needs the paid bank presets in tests/fixtures/private (not in the public repo)");
        return d;
    }

    inline juce::String md5 (const juce::MemoryBlock& m)
    {
        return juce::MD5 (m.getData(), m.getSize()).toHexString();
    }

    struct Golden { juce::String md5; juce::StringArray modules; };

    // golden.csv rows "path,md5,modules" (modules ';'-joined): path -> answer
    inline std::map<juce::String, Golden> readGolden (const juce::File& csv)
    {
        std::map<juce::String, Golden> out;
        juce::StringArray lines;
        lines.addLines (csv.loadFileAsString());
        for (auto& l : lines)
        {
            if (l.trim().isEmpty()) continue;
            auto c2 = l.lastIndexOfChar (',');
            auto c1 = l.substring (0, c2).lastIndexOfChar (',');
            auto path = l.substring (0, c1);
            if (path.startsWithChar ('"') && path.endsWithChar ('"'))
                path = path.substring (1, path.length() - 1).replace ("\"\"", "\"");
            Golden g;
            g.md5 = l.substring (c1 + 1, c2).trim();
            g.modules.addTokens (l.substring (c2 + 1).trim(), ";", {});
            g.modules.removeEmptyStrings();
            out[path] = g;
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

    // Decodes a "#zip#" state blob to its ValueTree (invalid tree on failure).
    inline juce::ValueTree decodeBlob (const juce::MemoryBlock& blob)
    {
        if (blob.getSize() < 7) return {};
        juce::MemoryInputStream raw (static_cast<const char*> (blob.getData()) + 6, blob.getSize() - 6, false);
        juce::GZIPDecompressorInputStream z (&raw, false, juce::GZIPDecompressorInputStream::zlibFormat);
        juce::MemoryBlock out;
        z.readIntoMemoryBlock (out);
        return juce::ValueTree::readFromData (out.getData(), out.getSize());
    }

    // Equal apart from the volatile "timestamp" property.
    inline bool sameState (juce::ValueTree a, juce::ValueTree b)
    {
        if (! a.isValid() || ! b.isValid()) return false;
        a = a.createCopy(); b = b.createCopy();
        a.removeProperty ("timestamp", nullptr); b.removeProperty ("timestamp", nullptr);
        return a.isEquivalentTo (b);
    }
}
