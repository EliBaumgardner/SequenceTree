export module SequenceTree.Processor:NodeFactory;

import "JuceKit/JuceProcessor.h";
import JuceKit.Core;
import SequenceTree.Core;
import std;

import :GraphState;

/*
    NodeFactory creates nodes and connections in the patch with the musical settings appropriate
    to their role. A new melody node inherits its parent's notes and repeat pattern. Its trigger
    limit starts independently so a cap on how often a voice enters the parent need not restrict
    the new branch.
*/

export enum class NodeCreationMode { Node, Modulator, TraversalFlag };

export class NodeFactory
{
public:

    NodeFactory(GraphState& state, JuceKit::Edit edit);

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

    JuceKit::Edit edit;
};
