#include "NativeOverlay.h"
#import <AppKit/AppKit.h>

namespace shapershell::host
{
bool anyMouseButtonDown() { return [NSEvent pressedMouseButtons] != 0; }

void keepOnTop (juce::Component& overlay)
{
    auto* peer = overlay.getPeer();
    if (peer == nullptr) return;
    auto* view = (NSView*) peer->getNativeHandle();
    NSView* parent = view.superview;
    if (parent == nil || parent.subviews.lastObject == view) return;
    [view retain];
    [view removeFromSuperview];
    [parent addSubview: view positioned: NSWindowAbove relativeTo: nil];
    [view release];
}

bool overlayIsInFront (juce::Component& overlay, juce::Point<int> p, int& siblings)
{
    siblings = 0;
    auto* peer = overlay.getPeer();
    if (peer == nullptr) return false;
    auto* view = (NSView*) peer->getNativeHandle();
    NSView* parent = view.superview;
    if (parent == nil) return false;
    siblings = (int) parent.subviews.count - 1;
    NSPoint pt = NSMakePoint (p.x, parent.isFlipped ? p.y : parent.bounds.size.height - p.y);
    NSView* hit = [parent hitTest: [parent convertPoint: pt toView: parent.superview]];
    const bool inFront = parent.subviews.lastObject == view;
    const bool hits = hit != nil && [hit isDescendantOf: view];
    if (! inFront || ! hits)
        NSLog (@"overlay: in front %d, click lands on %@", (int) inFront, NSStringFromClass ([hit class]));
    return inFront && hits;
}

struct OverlayEventFilter::Impl
{
    id monitor = nil;
    OverlayRouter router;
    juce::Component::SafePointer<juce::Component> overlay;

    static OverlayEvent kindOf (NSEvent* e)
    {
        switch (e.type)
        {
            case NSEventTypeMouseEntered:   return OverlayEvent::Entered;
            case NSEventTypeMouseExited:    return OverlayEvent::Exited;
            case NSEventTypeCursorUpdate:   return OverlayEvent::CursorUpdate;
            case NSEventTypeLeftMouseDown: case NSEventTypeRightMouseDown: case NSEventTypeOtherMouseDown:
                return OverlayEvent::Down;
            case NSEventTypeLeftMouseDragged: case NSEventTypeRightMouseDragged: case NSEventTypeOtherMouseDragged:
                return OverlayEvent::Dragged;
            case NSEventTypeLeftMouseUp: case NSEventTypeRightMouseUp: case NSEventTypeOtherMouseUp:
                return OverlayEvent::Up;
            case NSEventTypeScrollWheel:    return OverlayEvent::Scroll;
            default:                        return OverlayEvent::Moved;
        }
    }

    static void deliver (NSView* view, NSEvent* e)
    {
        switch (e.type)
        {
            case NSEventTypeMouseMoved:         [view mouseMoved: e]; break;
            case NSEventTypeLeftMouseDown:      [view mouseDown: e]; break;
            case NSEventTypeRightMouseDown:     [view rightMouseDown: e]; break;
            case NSEventTypeOtherMouseDown:     [view otherMouseDown: e]; break;
            case NSEventTypeLeftMouseDragged:   [view mouseDragged: e]; break;
            case NSEventTypeRightMouseDragged:  [view rightMouseDragged: e]; break;
            case NSEventTypeOtherMouseDragged:  [view otherMouseDragged: e]; break;
            case NSEventTypeLeftMouseUp:        [view mouseUp: e]; break;
            case NSEventTypeRightMouseUp:       [view rightMouseUp: e]; break;
            case NSEventTypeOtherMouseUp:       [view otherMouseUp: e]; break;
            case NSEventTypeScrollWheel:        [view scrollWheel: e]; break;
            default: break;
        }
    }

    NSEvent* filter (NSEvent* e)
    {
        if (overlay == nullptr) return e;
        auto* peer = overlay->getPeer();
        if (peer == nullptr) return e;
        auto* view = (NSView*) peer->getNativeHandle();
        if (view.window == nil || e.window != view.window) return e;

        const auto kind = kindOf (e);
        const bool inside = NSPointInRect ([view convertPoint: e.locationInWindow fromView: nil], view.bounds);
        bool hitIsOverlay = false, ownerIsOverlay = false;
        if (inside && (kind == OverlayEvent::Down || kind == OverlayEvent::Scroll))
        {
            NSView* root = view.window.contentView;
            NSPoint pt = root.superview != nil ? [root.superview convertPoint: e.locationInWindow fromView: nil] : e.locationInWindow;
            NSView* hit = [root hitTest: pt];
            hitIsOverlay = hit != nil && [hit isDescendantOf: view];
        }
        if (kind == OverlayEvent::Entered || kind == OverlayEvent::Exited || kind == OverlayEvent::CursorUpdate)
            ownerIsOverlay = e.trackingArea != nil && e.trackingArea.owner == view;

        switch (router.route (kind, inside, hitIsOverlay, ownerIsOverlay))
        {
            case OverlayRoute::Pass:      return e;
            case OverlayRoute::Drop:      return nil;
            case OverlayRoute::ToOverlay: deliver (view, e); return nil;
        }
        return e;
    }
};

OverlayEventFilter::OverlayEventFilter() : impl (std::make_unique<Impl>()) {}
OverlayEventFilter::~OverlayEventFilter() { stop(); }

void OverlayEventFilter::start (juce::Component& overlay)
{
    impl->overlay = &overlay;
    if (impl->monitor != nil) return;
    auto* self = impl.get();
    const NSEventMask mask = NSEventMaskMouseMoved | NSEventMaskMouseEntered | NSEventMaskMouseExited
                           | NSEventMaskCursorUpdate | NSEventMaskScrollWheel
                           | NSEventMaskLeftMouseDown | NSEventMaskLeftMouseDragged | NSEventMaskLeftMouseUp
                           | NSEventMaskRightMouseDown | NSEventMaskRightMouseDragged | NSEventMaskRightMouseUp
                           | NSEventMaskOtherMouseDown | NSEventMaskOtherMouseDragged | NSEventMaskOtherMouseUp;
    impl->monitor = [[NSEvent addLocalMonitorForEventsMatchingMask: mask
                                                           handler: ^NSEvent* (NSEvent* e) { return self->filter (e); }] retain];
}

void OverlayEventFilter::stop()
{
    if (impl == nullptr || impl->monitor == nil) return;
    [NSEvent removeMonitor: impl->monitor];
    [impl->monitor release];
    impl->monitor = nil;
}
}
