export module SequenceTree.Editor:GraphDocument;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
import SequenceTree.Core;
import SequenceTree.Processor;
import std;

/*
    GraphDocument translates gestures on the main canvas into changes to the patch. When two trees
    are joined, it records which voices should follow the new connection. Drawing an arrow to
    another root sends the current voice into that tree. Dropping a node onto the root starts the
    other tree's voices in parallel.
*/

export class GraphDocument : public KitUI::CanvasDocument
{
public:

    GraphDocument(GraphState& graphState, juce::UndoManager& undoManager, juce::ValueTree canvasSettings);

    juce::ValueTree findNode    (int nodeId) const override;
    juce::ValueTree addChildNode(int parentNodeId, juce::Point<int> position, const juce::ModifierKeys& mods) override;

    std::optional<int> growFrom(int nodeId) const override;

    void addRootNode(juce::Point<int> position) override;
    void moveNode   (juce::ValueTree nodeTree, juce::Point<int> position) override;
    void removeNode (int nodeId) override;

    void addDanglingArrow   (juce::ValueTree nodeTree, juce::Point<int> tipOffset)  override;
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
