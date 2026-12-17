module;

#include <cstddef>
#include <unordered_set>

export module SequenceTree.Editor:GraphDocument;

import SequenceTree.Core;
import SequenceTree.Interface;
import SequenceTree.Processor;

/*
    GraphDocument translates canvas edits into changes to the saved GraphState. The graph editor
    and the shared canvas library use GraphDocument to apply the same rules when creating, moving
    or connecting nodes.

    GraphDocument::canConnect checks whether a proposed arrow is allowed. For example, the graph
    cannot contain a second arrow between the same two nodes.
*/

export class GraphDocument : public ArsNovaUI::CanvasDocument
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

    bool canConnect(const ArsNovaUI::CanvasNode& startNode, const ArsNovaUI::CanvasNode& endNode) const override;

    NodeCreationMode creationMode = NodeCreationMode::Node;

    GraphState& graphState;

    juce::ValueTree canvasSettings;

private:

    void moveDescendants                (juce::ValueTree nodeTree, int deltaX, int deltaY, std::unordered_set<int>& visited, int draggedNodeId);
    void moveEncapsulatorWithEntryMember(int nodeId, int draggedNodeId, int deltaX, int deltaY);

    NodeFactory nodeFactory;
};
