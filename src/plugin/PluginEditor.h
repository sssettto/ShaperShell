#pragma once
#include "PluginProcessor.h"
#include "host/EditorRecolour.h"

namespace shapershell
{
// Shows ShaperBox's own editor, unmodified. The browser panel is added in a later task.
class PluginEditor : public juce::AudioProcessorEditor, private juce::ComponentListener
{
public:
    explicit PluginEditor (PluginProcessor&);
    ~PluginEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void componentMovedOrResized (juce::Component&, bool wasMoved, bool wasResized) override;
    PluginProcessor& proc;
    std::unique_ptr<juce::AudioProcessorEditor> inner;
    host::EditorRecolour recolour;
};
}
