#pragma once
#include "BankLibrary.h"

namespace shapershell
{
    struct ImportReport
    {
        juce::String bankId;
        int imported = 0;
        juce::StringArray duplicates;    // paths (relative to the folder) of exact copies skipped
        juce::StringArray notImported;   // paths of files that are not presets, or presets with no state
    };

    // Copies every ShaperBox preset under `folder` (subfolders included) into a new bank in
    // `library`, sorted A–Z. The folder itself is only read. Synchronous: call it off the UI thread.
    // `progress` is called on the same thread, with 0 to 1.
    ImportReport importFolder (const juce::File& folder, const juce::String& bankName, BankLibrary& library,
                               const std::function<void (float)>& progress = {});
}
