#pragma once

namespace shapershell::host
{
    // Where a mouse event goes when ShaperShell's drawer view sits over ShaperBox's editor.
    // ShaperBox (a JUCE plugin) tracks the pointer with an always-active tracking area, so it
    // gets movement and enter events even under the drawer; these rules keep them for the drawer.
    enum class OverlayEvent { Moved, Entered, Exited, CursorUpdate, Down, Dragged, Up, Scroll };
    enum class OverlayRoute { Pass, ToOverlay, Drop };

    class OverlayRouter
    {
    public:
        // insideOverlay: the event is over the drawer. hitIsOverlay: AppKit would deliver it to
        // the drawer anyway. ownerIsOverlay: an enter/exit/cursor event from the drawer's own tracking.
        OverlayRoute route (OverlayEvent e, bool insideOverlay, bool hitIsOverlay, bool ownerIsOverlay)
        {
            switch (e)
            {
                case OverlayEvent::Moved:
                    return insideOverlay ? OverlayRoute::ToOverlay : OverlayRoute::Pass;
                case OverlayEvent::Entered:
                case OverlayEvent::CursorUpdate:
                    return insideOverlay && ! ownerIsOverlay ? OverlayRoute::Drop : OverlayRoute::Pass;
                case OverlayEvent::Exited:
                    return OverlayRoute::Pass;
                case OverlayEvent::Down:
                    ownDrag = insideOverlay && ! hitIsOverlay;
                    return ownDrag ? OverlayRoute::ToOverlay : OverlayRoute::Pass;
                case OverlayEvent::Dragged:
                    return ownDrag ? OverlayRoute::ToOverlay : OverlayRoute::Pass;
                case OverlayEvent::Up:
                {
                    const bool mine = ownDrag;
                    ownDrag = false;
                    return mine ? OverlayRoute::ToOverlay : OverlayRoute::Pass;
                }
                case OverlayEvent::Scroll:
                    return insideOverlay && ! hitIsOverlay ? OverlayRoute::ToOverlay : OverlayRoute::Pass;
            }
            return OverlayRoute::Pass;
        }

    private:
        bool ownDrag = false;
    };
}
