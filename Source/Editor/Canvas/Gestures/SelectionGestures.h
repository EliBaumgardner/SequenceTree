#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "Processor/Document/Graph/Clipboard.h"

#include <vector>

/*
    The selection features of the graph canvas: choosing nodes, and copying, pasting and deleting
    the chosen ones from the keyboard or a right-click menu. A delete removes every selected node in
    one undo step, and a paste selects what it pasted. The clipboard it copies to is the document's,
    so a copy survives closing the window; the box selection itself comes from the canvas library.

    NodeController routes the mouse to it, and the editor's keys call it.
*/

class Node;
class NodeCanvas;
class GraphState;

class SelectionGestures
{
public:

    SelectionGestures(GraphState& graphState, juce::UndoManager& undoManager, NodeCanvas& nodeCanvas, Clipboard& clipboard)
        : graphState (graphState),
          undoManager(undoManager),
          nodeCanvas (nodeCanvas),
          clipboard  (clipboard)
    {}

    void copySelection  ();
    void deleteSelection();
    void pasteAt        (juce::Point<int> canvasPoint);

    void showSelectionMenu(juce::Point<int> canvasPoint);

private:

    std::vector<int> selectedNodeIds() const;

    GraphState&        graphState;
    juce::UndoManager& undoManager;
    NodeCanvas&        nodeCanvas;
    Clipboard&         clipboard;
};
