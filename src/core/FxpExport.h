#pragma once
#include "BankLibrary.h"

namespace shapershell
{
    // A VST2 "FBCh" program-chunk .fxp holding a ShaperBox 3 state, as ShaperBox writes it.
    juce::MemoryBlock makeFxp (const juce::MemoryBlock& blob, juce::uint32 fxVersion);

    // "3.6.3" -> 0x030603. 0 if empty.
    juce::uint32 fxVersionFromString (const juce::String& version);

    // fxVersion of an installed plugin bundle (its CFBundleShortVersionString); 0 if unreadable.
    juce::uint32 shaperBoxFxVersion (const juce::File& componentBundle);

    // Writes every preset of a bank as "<name>.fxp" into a new folder "<bank name>" (or
    // "<bank name> 2", ...) under destParent. Returns the folder, or File() on failure.
    // failed: the names of presets that couldn't be read or written.
    juce::File exportBank (const BankLibrary&, const juce::String& bankId,
                           const juce::File& destParent, juce::uint32 fxVersion,
                           juce::StringArray* failed = nullptr);
}
