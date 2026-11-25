#pragma once

#include <unordered_set>

#include <ArsNovaUI/Canvas/CanvasDocument.h>
#include <ArsNovaUI/Canvas/CanvasNode.h>
#include "Processor/Document/Graph/NodeFactory.h"

/*
    The graph as the canvas edits it: the graph's side of the canvas library's document, so every
    move, growth, connection and deletion the canvas makes is carried out on the saved graph under
    the graph's own rules. A node moves together with the nodes below it, a second arrow between the
    same two nodes or an arrow from a modulator into a root is refused, and a traversal flag is
    removed rather than left unattached when its arrow goes. What a drag creates (node, modulator or
    traversal flag) and the settings new arrows start with are chosen in the bars.

    PluginEditor owns it; the canvas, the gesture classes and the bars hold it. It runs on the
    message thread.
*/

class GraphState;

class GraphDocument : public ArsNovaUI::CanvasDocument
{
public:

    struct ArrowOwnership;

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

    ArrowOwnership ownershipOf(int startNodeId, int endNodeId) const;

    struct ArrowOwnership
    {
        int ownerNodeId;
        int childNodeId;
    };

    NodeCreationMode creationMode = NodeCreationMode::Node;

    GraphState& graphState;

    juce::ValueTree canvasSettings;

private:

    void moveDescendants                (juce::ValueTree nodeTree, int deltaX, int deltaY, std::unordered_set<int>& visited, int draggedNodeId);
    void moveEncapsulatorWithEntryMember(int nodeId, int draggedNodeId, int deltaX, int deltaY);

    NodeFactory nodeFactory;
};
