#pragma once
#include <juce_core/juce_core.h>
#include <optional>

namespace shapershell
{
    enum class PresetFormat { Fst, Fxp, VstPreset, AuPreset, Unknown };

    // By file extension, case-insensitive.
    PresetFormat detectFormat (const juce::File&);

    // The ShaperBox 3 state blob ("#zip#\0" + the complete zlib stream) inside a preset
    // file, byte for byte as stored; nullopt if there is none or it is truncated.
    std::optional<juce::MemoryBlock> extractState (const juce::File&);
}
