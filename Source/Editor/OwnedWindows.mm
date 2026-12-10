#include "OwnedWindows.h"

#import <AppKit/AppKit.h>

static NSWindow* nativeWindowOf(juce::Component& component)
{
    juce::ComponentPeer* const peer = component.getPeer();

    if (peer == nullptr) {
        return nil;
    }

    NSView* const view = static_cast<NSView*>(peer->getNativeHandle());

    return [view window];
}

void OwnedWindows::keepInFront(juce::Component& window, juce::Component& owner)
{
    NSWindow* const child  = nativeWindowOf(window);
    NSWindow* const parent = nativeWindowOf(owner);

    if (child == nil || parent == nil || child == parent || [child parentWindow] == parent) {
        return;
    }

    if ([child parentWindow] != nil) {
        [[child parentWindow] removeChildWindow: child];
    }

    [parent addChildWindow: child ordered: NSWindowAbove];
}

void OwnedWindows::release(juce::Component& window)
{
    NSWindow* const child = nativeWindowOf(window);

    if (child == nil || [child parentWindow] == nil) {
        return;
    }

    [[child parentWindow] removeChildWindow: child];
}
