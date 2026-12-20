#pragma once
#include "PluginProcessor.h"
#include "host/EditorRecolour.h"
#include "ui/BrowserPanel.h"

namespace shapershell
{
// ShaperShell's preset browser on the left, ShaperBox's own editor, unmodified, on the right.
class PluginEditor : public juce::AudioProcessorEditor, private juce::ComponentListener
{
public:
    explicit PluginEditor (PluginProcessor&);
    ~PluginEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void componentMovedOrResized (juce::Component&, bool wasMoved, bool wasResized) override;
    void updateSize();
    PluginProcessor& proc;
    std::unique_ptr<juce::AudioProcessorEditor> inner;
    host::EditorRecolour recolour;
    std::unique_ptr<ui::BrowserPanel> browser;
};
}
