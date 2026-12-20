#include "EditorRecolour.h"
#import <AppKit/AppKit.h>
#import <QuartzCore/QuartzCore.h>
#import <CoreImage/CoreImage.h>

namespace shapershell::host
{
EditorRecolour::~EditorRecolour() { detach(); }

void EditorRecolour::attach (juce::Component& editorRoot)
{
    root = &editorRoot;
    startTimer (500);
    apply();
}

void EditorRecolour::setCube (const juce::MemoryBlock& c, int size)
{
    cube = c;
    cubeSize = size;
    apply();
}

void EditorRecolour::detach()
{
    stopTimer();
    cube.reset();
    apply();
    root = nullptr;
}

void EditorRecolour::timerCallback() { apply(); }

void EditorRecolour::apply()
{
    filtered = 0;
    if (root == nullptr) return;
    auto* peer = root->getPeer();
    if (peer == nullptr) return;
    auto* rootView = (NSView*) peer->getNativeHandle();
    if (rootView == nil) return;
    lastRootView = (__bridge void*) rootView;

    CIFilter* filter = nil;
    if (! cube.isEmpty() && cubeSize > 1)
    {
        filter = [CIFilter filterWithName: @"CIColorCube"];
        [filter setValue: @(cubeSize) forKey: @"inputCubeDimension"];
        [filter setValue: [NSData dataWithBytes: cube.getData() length: cube.getSize()] forKey: @"inputCubeData"];
    }

    // The hosted plugin's editor is a native subview of our peer's view (JUCE draws its own
    // components into the peer view itself, so every subview belongs to the plugin).
    for (NSView* v in rootView.subviews)
    {
        v.wantsLayer = YES;
        v.layerUsesCoreImageFilters = YES;
        v.layer.filters = filter != nil ? @[ filter ] : nil;
        if (filter != nil) ++filtered;
    }
}
}
