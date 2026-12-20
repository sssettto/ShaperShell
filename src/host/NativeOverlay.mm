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
}
