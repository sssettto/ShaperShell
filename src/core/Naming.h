#pragma once
#include <juce_core/juce_core.h>

namespace shapershell
{
    // A bank folder's name without pack decorations ("! ## X - SHAPERBOX 3 BANK" -> "X").
    // Never empty: falls back to the trimmed folder name.
    juce::String cleanBankName (const juce::String& folderName);

    // A preset file's stem: NFC, trimmed, a leading "[SHAPERBOX]" removed.
    juce::String cleanPresetName (const juce::String& fileStem);

    // A file/folder name macOS accepts: no '/', ':', '\\' or control characters, not hidden,
    // at most 120 characters, never empty ("untitled").
    juce::String safeFileName (const juce::String& name);

    // Unicode NFC normalisation (macOS file names are often NFD).
    juce::String toNFC (const juce::String&);
}
