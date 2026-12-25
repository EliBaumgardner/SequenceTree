export module SequenceTree.Processor:GraphState;

import "JuceKit/JuceProcessor.h";
import JuceKit.Core;
import SequenceTree.Core;
import std;

import :ArrowBindingOps;
import :EncapsulationOps;
import :NodeIndex;
import :TraversalState;
import :ValueTreeIdentifiers;

/*
    GraphState maintains the nodes, connections and voice assignments in the editable patch. Each
    node stores its outgoing arrows. Deleting a destination therefore also removes arrows from the
    nodes that pointed to it. Grouping those changes lets a single undo restore the connected
    phrase.
*/

export class GraphState {

public:

    struct ArrowOwnership;

    juce::ValueTree addRootNode         (JuceKit::Edit edit);
    juce::ValueTree addChildNode        (int parentNodeId, const juce::Identifier& nodeType, JuceKit::Edit edit);
    juce::ValueTree addTraversalFlagNode(int parentNodeId, JuceKit::Edit edit);

    juce::ValueTree addModulator(int parentNodeId, NodeInfo::Kind kind, JuceKit::Edit edit);

    juce::ValueTree getNodeParent(int nodeId) const;
    juce::ValueTree getMidiNotes (int nodeId) const;
    juce::ValueTree getConnection(int parentNodeId, int childNodeId) const;

    ArrowOwnership ownershipOf(int startNodeId, int endNodeId) const;

    void connectNodes   (int parentNodeId, int childNodeId, JuceKit::Edit edit);
    void disconnectNodes(int parentNodeId, int childNodeId, JuceKit::Edit edit);
    void removeNode     (int nodeId, JuceKit::Edit edit);

    void addMidiNote    (int nodeId, NodeInfo::Note note, JuceKit::Edit edit);
    void setNodeColour  (int nodeId, const juce::String& colourText, JuceKit::Edit edit);
    void setNodePosition(juce::ValueTree node, NodeInfo::Position nodePosition, JuceKit::Edit edit);
    void shiftNodes     (const std::unordered_set<int>& nodeIds, juce::Point<int> offset, JuceKit::Edit edit);

    void replaceState(const juce::ValueTree& restoredNodeMap, const juce::ValueTree& restoredTraversalMap);

    NodeInfo::Position getNodePosition(int nodeId) const;

    bool connectsToOtherTreeRoot(int parentNodeId, int childNodeId) const;

    std::vector<int> nodeIdsBetween(int startNodeId, int endNodeId) const;

    static NodeInfo::Kind kindOf(const juce::ValueTree& node);

    static juce::String findNodeMapProblem(const juce::ValueTree& restoredNodeMap);

    struct ArrowOwnership
    {
        int ownerNodeId;
        int childNodeId;
    };

    juce::ValueTree nodeMap { ValueTreeIdentifiers::NodeMap };

    NodeIndex nodeIndex { nodeMap };

    EncapsulationOps encapsulation {*this};
    ArrowBindingOps  arrows        {*this};

    TraversalState traversals {*this};

private:

    juce::ValueTree addModulatorNode(juce::ValueTree parentNode, NodeInfo::Kind kind, int newNodeId, JuceKit::Edit edit);

    void collectDescendants(std::vector<int>& spanNodeIds) const;

    std::unordered_map<int, int> searchParentLinks(int startNodeId, int endNodeId) const;
};
