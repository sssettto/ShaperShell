#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "host/HostedShaperBox.h"
#include "AuditionHistory.h"
#include "DryDelay.h"
#include <functional>

namespace shapershell
{
class PluginProcessor : public juce::AudioProcessor,
                        private juce::AsyncUpdater,
                        private juce::AudioProcessorListener
{
public:
    struct Options
    {
        // Loads ShaperBox into the given host. Default: ShaperBox's AU inside ShaperShell's AU,
        // its VST3 otherwise.
        std::function<bool (host::HostedShaperBox&, juce::String& error)> loader;
        juce::File dataDir;        // where params-<format>.json is cached; default ~/Music/ShaperShell
        juce::String formatName;   // "au" or "vst3"; default from the wrapper type
    };

    PluginProcessor();
    explicit PluginProcessor (Options);
    ~PluginProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    using AudioProcessor::processBlockBypassed;
    void reset() override;
    void setNonRealtime (bool) noexcept override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "ShaperShell"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override;

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    host::HostedShaperBox& shaperBox() { return sb; }
    const juce::String& loadError() const { return error; }

    // Loads a raw "#zip#" preset into ShaperBox and remembers which one it is.
    bool loadPreset (const juce::MemoryBlock& blob, const juce::String& id, const juce::String& name,
                     const juce::MemoryBlock* reference = nullptr);
    juce::MemoryBlock currentState();
    juce::MemoryBlock presetBaseline() const;
    bool isEdited();
    bool startNewPreset (const juce::String& bank, const juce::MemoryBlock&);
    bool awaitingBaseline() const;
    void restoreBaseline (const juce::MemoryBlock&);
    void adoptSavedPreset (const juce::String& id, const juce::String& name, const juce::MemoryBlock&);
    AuditionHistory history;
    unsigned restoreRevision() const { return restores.load(); }
    unsigned presetRevision() const { return revision.load(); }
    juce::String currentPresetId() const;
    juce::String currentPresetName() const;

    // ShaperShell's own saved settings (panelOpen, lastSection), saved with the project.
    juce::var getShellSetting (const juce::Identifier&) const;
    void setShellSetting (const juce::Identifier&, const juce::var&);

    std::function<void()> onPresetChanged;   // message thread; set by the editor

private:
    void createParameters (const juce::String& formatName, const juce::File& dataDir);
    void handleAsyncUpdate() override;

    // ShaperBox's delay depends on the preset and its settings, so follow it as it changes.
    void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override {}
    void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails&) override;
    void updateLatency();

    host::HostedShaperBox sb;
    juce::String error;
    juce::MemoryBlock lastRawState;   // returned unchanged on save while ShaperBox can't load
    juce::var shell;                  // DynamicObject: presetId, presetName, panelOpen, lastSection
    mutable juce::CriticalSection shellLock;
    juce::MemoryBlock baseline;
    bool needsBaseline = true;
    std::atomic<unsigned> revision { 0 }, restores { 0 };
    std::atomic<bool> presetNews { false };   // an update is due for onPresetChanged, not just the delay
    juce::AudioBuffer<float> work;            // main input plus silent sidechain channels
    DryDelay dry;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginProcessor)
};
}
