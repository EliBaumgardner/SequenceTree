module;

#include <cstddef>
#include <span>

export module SequenceTree.Processor:NodeFactory;

import SequenceTree.Core;
import SequenceTree.Libraries;

import :GraphState;

/*
    NodeFactory creates nodes and arrows in GraphState for canvas gestures and paste operations.
    NodeFactory::createRootNode gives a new root its initial note and traversal. A new child can
    inherit its parent's notes and limits.

    The selected creation mode and the parent determine what a drag creates. The caller groups the
    resulting graph changes into an undo step.
*/

export enum class NodeCreationMode { Node, Modulator, TraversalFlag };

export class NodeFactory
{
public:

    NodeFactory(GraphState& state, juce::UndoManager* undoManager);

    void createRootNode(const NodeInfo::Position& nodePosition);

    void createDanglingArrow (juce::ValueTree nodeTree, const juce::Point<int>& tipOffset, ArrowInfo::Settings arrowInfo);
    void setDanglingArrowTip (juce::ValueTree arrowTree, const juce::Point<int>& tipOffset);
    void destroyDanglingArrow(juce::ValueTree arrowTree);

    void applyArrowInfo(int parentNodeId, int childNodeId, ArrowInfo::Settings arrowInfo, ArrowInfo::Type rootConnectionType);

    juce::ValueTree create(NodeCreationMode mode, int parentNodeId, bool makeAlternative, const NodeInfo::Position& position);

    juce::ValueTree createNode             (int parentNodeId, const juce::Identifier& nodeType, const NodeInfo::Position& nodePosition);
    juce::ValueTree createTraversalFlagNode(int parentNodeId, const NodeInfo::Position& nodePosition);
    juce::ValueTree createEncapsulator     (std::span<const int> memberNodeIds);
    juce::ValueTree createModulatorNode    (NodeInfo::Kind kind, int parentNodeId, const NodeInfo::Position& nodePosition);

private:

    void setDefaultNodeNote (int nodeId);
    void setDefaultTraversal(int nodeId);

    void inheritFromParent(int parentNodeId, int newNodeId, juce::ValueTree newNode);

    void swapBindingsForAlternative(ArrowInfo::Settings& arrowInfo, const juce::ValueTree& newArrow) const;

    GraphState& state;

    juce::UndoManager* undoManager;
};
