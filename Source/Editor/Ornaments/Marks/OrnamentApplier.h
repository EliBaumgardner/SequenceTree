#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "Editor/Canvas/Gestures/CanvasToolHandler.h"

/*
    The ornament tool on the graph canvas: a click on a node puts the active ornament on it, unless
    the ornament's figure is not complete, and a click anywhere else turns the tool off. A
    right-click on an ornament's mark takes the ornament off, at once with Shift or from a menu
    otherwise. Each change is one undo step.

    NodeController routes to it.
*/

class NodeCanvas;
class OrnamentLibraries;
class OrnamentMarkView;

class OrnamentApplier : public CanvasToolHandler
{
public:

    OrnamentApplier(NodeCanvas& nodeCanvas, OrnamentLibraries& ornamentLibraries, juce::UndoManager& undoManager);

    bool respondToToolMouse(const juce::MouseEvent& event, MouseAction action) override;

    void switchTool        (NodeCanvas& canvas, ToolSwitch toolSwitch) override;
    void respondToMarkClick(const juce::MouseEvent& event, OrnamentMarkView& markView);

private:

    NodeCanvas&        nodeCanvas;
    OrnamentLibraries& ornamentLibraries;
    juce::UndoManager& undoManager;
};
