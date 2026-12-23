#pragma once
#include <juce_core/juce_core.h>
#include <functional>

namespace shapershell
{
    // The word lists behind chain names: short, easy to say and spell, and fine in any pairing.
    const juce::StringArray& chainAdjectives();
    const juce::StringArray& chainNouns();

    // An adjective-noun name such as "Silent Glacier", avoiding names already in use.
    juce::String makeChainName (juce::Random&, const std::function<bool (const juce::String&)>& taken);
}
