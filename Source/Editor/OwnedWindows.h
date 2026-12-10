#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <ArsNovaUI/PopupWindow.h>

/*
    Keeps the editor's own windows - the traversal rules, ornament, settings and allowed traversals
    windows - in front of the window the editor sits in: the standalone app's main window or the
    host's plugin window. On macOS each one becomes a child of that window, so clicking the canvas
    never buries it, it is never ordered above other applications, and it moves with that window.
    A window is released when it is closed, replaced or destroyed, or the system would show it again
    with its owner. Elsewhere attaching and releasing do nothing.

    Every window the editor opens goes through show, and its owner releases it when the owner goes.
    Context menus and dialogs need nothing: menus open above everything and close on the next click
    outside them, and dialogs are drawn inside the editor's window.
*/

namespace OwnedWindows
{

void show   (ArsNovaUI::PopupWindowLauncher& launcher, juce::Component& origin);
void show   (ArsNovaUI::PopupWindowLauncher& launcher, juce::Component& origin, const ArsNovaUI::PopupWindowLauncher::ContentFactory& factory);
void release(ArsNovaUI::PopupWindowLauncher& launcher);

void keepInFront(juce::Component& window, juce::Component& owner);
void release    (juce::Component& window);

}
