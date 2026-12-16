#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "Processor/Document/Graph/Clipboard.h"

#include <vector>

/*
    SelectionGestures applies graph editing commands to the nodes selected on NodeCanvas.
    NodeController opens the selection menu and EditorCommandManager routes keyboard shortcuts to
    the same operations.

    The document owns the Clipboard, so copied nodes survive closing the editor.
    SelectionGestures::pasteAt selects the newly created nodes.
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
