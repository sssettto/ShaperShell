#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace shapershell::host
{
    // Recolours the hosted plugin's native editor view on screen with a CIColorCube filter
    // attached to its layer. Only pixels change: events and audio are untouched.
    // The native view appears asynchronously, so a timer (re)applies the filter.
    class EditorRecolour : private juce::Timer
    {
    public:
        EditorRecolour() = default;
        ~EditorRecolour() override;

        void attach (juce::Component& editorRoot);        // the component whose peer holds the plugin view
        void setCube (const juce::MemoryBlock& rgbaFloatCube, int size);   // empty cube = no filter
        void detach();
        void exclude (juce::Component* overlay) { excluded = overlay; }   // ShaperShell's own view, left as is
        int numViewsFiltered() const { return filtered; }

    private:
        void timerCallback() override;
        void apply();
        juce::Component::SafePointer<juce::Component> root;
        juce::MemoryBlock cube;
        int cubeSize = 0;
        int filtered = 0;
        void* lastRootView = nullptr;
        juce::Component::SafePointer<juce::Component> excluded;
    };
}
