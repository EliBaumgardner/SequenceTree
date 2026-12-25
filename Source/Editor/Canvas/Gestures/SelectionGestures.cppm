export module SequenceTree.Editor:SelectionGestures;

import "JuceKit/JuceInterface.h";
import SequenceTree.Processor;
import std;

/*
    SelectionGestures applies clipboard and deletion commands to the nodes selected on the graph.
    Pasting creates nodes in the patch before their drawings appear. The canvas selects the new
    copies as they appear so the next drag moves the copies and leaves the originals in place.
*/

export class NodeCanvas;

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
