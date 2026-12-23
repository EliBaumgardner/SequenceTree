export module SequenceTree.Editor:GraphDocument;

import "Libraries/JuceInterface.h";
import SequenceTree.Core;
import SequenceTree.Processor;
import std;

/*
    GraphDocument translates canvas edits into changes to the saved GraphState. The graph editor
    and the shared canvas library use GraphDocument to apply the same rules when creating, moving
    or connecting nodes.

    GraphDocument::canConnect checks whether a proposed arrow is allowed. For example, a node
    cannot have two arrows to the same child, but the child may have an arrow back.
*/

export class GraphDocument : public KitUI::CanvasDocument
{
public:

    GraphDocument(GraphState& graphState, juce::UndoManager& undoManager, juce::ValueTree canvasSettings);

    juce::ValueTree findNode    (int nodeId) const override;
    juce::ValueTree addChildNode(int parentNodeId, juce::Point<int> position, const juce::ModifierKeys& mods) override;

    int growFrom(int nodeId) const override;

    void addRootNode(juce::Point<int> position) override;
    void moveNode   (juce::ValueTree nodeTree, juce::Point<int> position) override;
    void removeNode (int nodeId) override;

    void addDanglingArrow   (juce::ValueTree nodeTree, juce::Point<int> tipOffset) override;
    void setDanglingArrowTip(juce::ValueTree arrowTree, juce::Point<int> tipOffset) override;
    void removeDanglingArrow(juce::ValueTree arrowTree) override;

    void connect   (int parentNodeId, int childNodeId, ConnectionGesture gesture) override;
    void disconnect(int startNodeId, int endNodeId) override;

    bool canConnect(const KitUI::CanvasNode& startNode, const KitUI::CanvasNode& endNode) const override;

    NodeCreationMode creationMode = NodeCreationMode::Node;

    GraphState& graphState;

    juce::ValueTree canvasSettings;

private:

    std::unordered_set<int> collectMovedIds(int draggedNodeId) const;

    NodeFactory nodeFactory;
};
