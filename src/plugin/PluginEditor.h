#pragma once
#include "PluginProcessor.h"
#include "host/EditorRecolour.h"
#include "ui/Drawer.h"

namespace shapershell
{
// ShaperBox's own editor, unmodified, at its own size. ShaperShell's preset browser is a drawer
// that slides out over ShaperBox's left side from the window's left edge.
class PluginEditor : public juce::AudioProcessorEditor, private juce::ComponentListener
{
public:
    explicit PluginEditor (PluginProcessor&);
    ~PluginEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void parentHierarchyChanged() override;
    void visibilityChanged() override;
    ui::Drawer& getDrawer() { return *drawer; }

private:
    void componentMovedOrResized (juce::Component&, bool wasMoved, bool wasResized) override;
    void updateSize();
    PluginProcessor& proc;
    std::unique_ptr<juce::AudioProcessorEditor> inner;
    host::EditorRecolour recolour;
    std::unique_ptr<ui::Drawer> drawer;
};
}
