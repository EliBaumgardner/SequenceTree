#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <ArsNovaUI/PopupWindow.h>
#include "Core/Model/ArrowInfo.h"

/*
    ArrowMenu opens when the user right-clicks an arrow on the graph canvas. NodeController passes
    the selected arrow to ArrowMenu::showArrowContextMenu. The menu opens ArrowTraversalGate to
    choose which traversals can follow the arrow and offers synchronization for arrows leading to
    a modulator root.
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
