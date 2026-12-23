#include "NativeOverlay.h"

// Away from macOS the drawer sits beside ShaperBox in the plugin's own window, so there is no
// view to keep on top and no mouse events to keep apart.
namespace shapershell::host
{
bool anyMouseButtonDown() { return juce::ModifierKeys::getCurrentModifiersRealtime().isAnyMouseButtonDown(); }
void keepOnTop (juce::Component&) {}
bool overlayIsInFront (juce::Component&, juce::Point<int>, int& siblings) { siblings = 0; return false; }

struct OverlayEventFilter::Impl {};
OverlayEventFilter::OverlayEventFilter() = default;
OverlayEventFilter::~OverlayEventFilter() = default;
void OverlayEventFilter::start (juce::Component&) {}
void OverlayEventFilter::stop() {}
}
