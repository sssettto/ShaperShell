#pragma once
#include "StateWrap.h"

namespace shapershell::host
{
    inline constexpr const char* kShaperBoxAuId   = "AudioUnit:Effects/aumf,CGL3,Cabl";
    inline constexpr const char* kShaperBoxVst3   = "/Library/Audio/Plug-Ins/VST3/ShaperBox 3.vst3";

    // Owns one instance of the user's installed ShaperBox 3 and forwards to it.
    class HostedShaperBox
    {
    public:
        bool load (PluginFormat, double sampleRate, int blockSize, juce::String& error);
        bool wasFound() const { return present; }   // installed, whether or not it loaded
        bool isLoaded() const { return plugin != nullptr; }
        juce::AudioPluginInstance* instance() const { return plugin.get(); }
        PluginFormat format() const { return fmt; }

        void prepare (double sampleRate, int blockSize);
        void release();
        void process (juce::AudioBuffer<float>&, juce::MidiBuffer&);

        juce::MemoryBlock getState() const;                  // ShaperBox's host-side state
        bool setState (const juce::MemoryBlock& hostState);
        bool setPresetBlob (const juce::MemoryBlock& blob);  // raw "#zip#" preset blob

        void setSearchOverrideForTests (const juce::String& fileOrIdentifier) { override = fileOrIdentifier; }

    private:
        std::unique_ptr<juce::AudioPluginInstance> plugin;
        PluginFormat fmt = PluginFormat::AU;
        juce::String override;
        bool present = false;
    };
}
