#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <ArsNovaUI/PopupWindow.h>
#include "Core/Model/ArrowInfo.h"

/*
    The right-click menu of an arrow on the graph canvas. It opens the arrow's traversal gate, the
    window that decides which traversals may follow the arrow, and, on an arrow into a modulator
    root, turns sync on or off. Each change is one undo step on the arrow's settings, which are
    stored on whichever end of the arrow lists the other as its child.

    NodeController owns it and opens it on a right-click near an arrow.
*/

class Arrow;
class GraphState;

class ArrowMenu
{
public:

    ArrowMenu(juce::Component& nodeCanvas, GraphState& graphState, juce::UndoManager& undoManager);
    ~ArrowMenu();

    void showArrowContextMenu(Arrow* arrow);

private:

    void setArrowSync(const Arrow* arrow, bool shouldSync);

    bool connectsToModulatorRoot(const Arrow* arrow) const;

    juce::ValueTree connectionTreeFor(const Arrow* arrow) const;

    juce::Component&   nodeCanvas;
    GraphState&        graphState;
    juce::UndoManager& undoManager;

    ArsNovaUI::PopupWindowLauncher traversalGateLauncher { "Allowed Traversals" };
};
