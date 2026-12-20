#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

namespace sbprobe
{
    enum class Format { AU, VST3 };

    inline const char* kAuName      = "ShaperBox 3";
    inline const char* kVst3Path    = "/Library/Audio/Plug-Ins/VST3/ShaperBox 3.vst3";

    // Finds ShaperBox's description for the given format; false if not installed.
    bool findShaperBox (Format, juce::PluginDescription& out);

    juce::StringArray commandNames();
    int run (const juce::String& command, const juce::StringArray& args);
}
