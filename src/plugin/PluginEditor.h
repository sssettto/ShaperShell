#pragma once
#include "PluginProcessor.h"
#include "ui/Drawer.h"

namespace shapershell
{
// ShaperBox's own editor, unmodified, at its own size. ShaperShell's preset browser is a drawer
// that slides out over one side of it. Without ShaperBox there is only a notice.
class PluginEditor : public juce::AudioProcessorEditor, private juce::ComponentListener
{
public:
    explicit PluginEditor (PluginProcessor&);
    ~PluginEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void parentHierarchyChanged() override;
    void visibilityChanged() override;
    ui::Drawer* getDrawer() { return drawer.get(); }   // null without ShaperBox

    struct Notice { juce::String title, body; };
    static Notice noticeWithout (const host::HostedShaperBox&);   // what the window says when ShaperBox isn't there

private:
    void componentMovedOrResized (juce::Component&, bool wasMoved, bool wasResized) override;
    void updateSize();
    PluginProcessor& proc;
    std::unique_ptr<juce::AudioProcessorEditor> inner;
    std::unique_ptr<ui::Drawer> drawer;
};
}
