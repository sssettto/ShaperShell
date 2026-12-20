#pragma once
#include "Commands.h"

namespace sbprobe
{
    // Creates a ShaperBox instance of the given format, prepared at 44.1 kHz / 512.
    std::unique_ptr<juce::AudioPluginInstance> loadShaperBox (Format, juce::String& error);

    // Offset of "#zip#\0" in data, or -1.
    int zipOffset (const juce::MemoryBlock&);

    // Decodes the ValueTree inside a state (any bytes before "#zip#" are ignored).
    juce::ValueTree decodeState (const juce::MemoryBlock&);

    // First differing property path between two trees ("" if equivalent), ignoring props named in `ignore`.
    juce::String firstDifference (const juce::ValueTree& a, const juce::ValueTree& b,
                                  const juce::StringArray& ignore, const juce::String& path = {});

    // First setting in `src` that is missing from or different in `got` ("" if none).
    // `got` may contain extra children and properties (ShaperBox adds new settings when upgrading).
    // Children are matched by type + "id" property, else by position among siblings of that type.
    juce::String firstMissing (const juce::ValueTree& src, const juce::ValueTree& got,
                               const juce::StringArray& ignoreProps, const juce::StringArray& ignoreTypes,
                               const juce::String& path = {});
}
