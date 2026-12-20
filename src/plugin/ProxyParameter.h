#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

namespace shapershell
{
    // One of ShaperShell's parameters standing in for one of ShaperBox's: same id, name,
    // default and text. Host changes go to ShaperBox. ShaperBox's own changes are reported
    // to the host only inside a gesture (the user dragging in ShaperBox's UI), so values
    // echoed back from host automation are never reported as edits; after a preset load,
    // reportIfChanged() tells the host the new values. Without a target it holds its own
    // value, so a project's automation lanes survive while ShaperBox is missing.
    class ProxyParameter : public juce::AudioProcessorParameterWithID,
                           private juce::AudioProcessorParameter::Listener
    {
    public:
        ProxyParameter (const juce::String& id, const juce::String& name, float defaultValue,
                        juce::AudioProcessorParameter* target);
        ~ProxyParameter() override;

        float getValue() const override;
        void setValue (float) override;
        float getDefaultValue() const override { return def; }
        juce::String getText (float, int) const override;
        float getValueForText (const juce::String&) const override;
        int getNumSteps() const override;
        bool isDiscrete() const override;
        bool isBoolean() const override;
        juce::String getLabel() const override;
        bool isAutomatable() const override;

        // Reports ShaperBox's current value to the host if it differs from the last one reported.
        void reportIfChanged();

    private:
        void parameterValueChanged (int, float) override;
        void parameterGestureChanged (int, bool) override;

        juce::AudioProcessorParameter* target;
        const float def;
        std::atomic<float> value;          // own value; mirrors the target's when there is one
        std::atomic<float> lastReported;   // last value the host knows about
        std::atomic<int> gestureDepth { 0 };
        static thread_local bool settingFromHost;
    };
}
