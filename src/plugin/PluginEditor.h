#pragma once
#include "PluginProcessor.h"
#include "host/EditorRecolour.h"
#include "ui/Drawer.h"
#include "core/Theme.h"

namespace shapershell
{
// ShaperBox's own editor, unmodified, at its own size. ShaperShell's preset browser is a drawer
// that slides out over ShaperBox's left side from the window's left edge.
class PluginEditor : public juce::AudioProcessorEditor, private juce::ComponentListener, private juce::ChangeListener
{
public:
    explicit PluginEditor (PluginProcessor&);
    ~PluginEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void parentHierarchyChanged() override;
    void visibilityChanged() override;
    ui::Drawer& getDrawer() { return *drawer; }
    void showTheme (const Theme&);   // ShaperBox's editor and the browser in this theme (normally the active one)

private:
    void componentMovedOrResized (juce::Component&, bool wasMoved, bool wasResized) override;
    void updateSize();
    void changeListenerCallback (juce::ChangeBroadcaster*) override;   // the theme changed
    PluginProcessor& proc;
    std::unique_ptr<juce::AudioProcessorEditor> inner;
    juce::SharedResourcePointer<ThemeStore> themes;
    host::EditorRecolour recolour;
    std::unique_ptr<ui::Drawer> drawer;
};
}
