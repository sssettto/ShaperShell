#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "OverlayRoute.h"

namespace shapershell::host
{
    // Whether any mouse button is held, wherever the pointer is (also during drags in the
    // hosted plugin's own view, which JUCE doesn't see).
    bool anyMouseButtonDown();

    // Keeps a component that sits on its own native view (added to the desktop inside the plugin
    // window's view) above its sibling views, such as ShaperBox's editor, which appears later.
    void keepOnTop (juce::Component& overlay);

    // For checks: the overlay's view is in front of its siblings, and a click at `p` (in the
    // overlay's parent view) lands on it. Also reports how many sibling views there are.
    bool overlayIsInFront (juce::Component& overlay, juce::Point<int> p, int& siblings);

    // While started, mouse events over the overlay's view go to the overlay and not to the
    // views underneath (ShaperBox's editor), following OverlayRouter's rules.
    class OverlayEventFilter
    {
    public:
        OverlayEventFilter();
        ~OverlayEventFilter();
        void start (juce::Component& overlay);
        void stop();
    private:
        struct Impl;
        std::unique_ptr<Impl> impl;
    };
}
