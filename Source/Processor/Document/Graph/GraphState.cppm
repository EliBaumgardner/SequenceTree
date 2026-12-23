export module SequenceTree.Processor:GraphState;

import "Libraries/JuceProcessor.h";
import SequenceTree.Core;
import std;

import :ArrowBindingOps;
import :EncapsulationOps;
import :TraversalState;

/*
    GraphState stores the editable graph in the plugin document. GraphDocument uses GraphState to
    apply canvas edits on the message thread. RTGraphBuilder reads the saved nodes and connections
    to build the separate graph used for playback.

    GraphState keeps node identifiers and parent links consistent as connections change, including
    when the user pastes nodes or undoes an edit.
*/

export class GraphState : public juce::ValueTree::Listener {

public:

    struct ArrowOwnership;

    GraphState();
    GraphState(const GraphState&) = delete;
    ~GraphState() override;

    GraphState& operator=(const GraphState&) = delete;

    juce::ValueTree addRootNode         (juce::UndoManager* undoManager);
    juce::ValueTree addChildNode        (int parentNodeId, const juce::Identifier& nodeType, juce::UndoManager* undoManager);
    juce::ValueTree addTraversalFlagNode(int parentNodeId, juce::UndoManager* undoManager);

    juce::ValueTree addModulator(int parentNodeId, NodeInfo::Kind kind, juce::UndoManager* undoManager);

    juce::ValueTree getNode      (int nodeId) const;
    juce::ValueTree getNodeParent(int nodeId) const;
    juce::ValueTree getMidiNotes (int nodeId) const;
    juce::ValueTree getConnection(int parentNodeId, int childNodeId) const;

    ArrowOwnership ownershipOf(int startNodeId, int endNodeId) const;

    void connectNodes   (int parentNodeId, int childNodeId, juce::UndoManager* undoManager);
    void disconnectNodes(int parentNodeId, int childNodeId, juce::UndoManager* undoManager);
    void removeNode     (int nodeId, juce::UndoManager* undoManager);

    void addMidiNote    (int nodeId, NodeInfo::Note note, juce::UndoManager* undoManager);
    void setNodeColour  (int nodeId, const juce::String& colourText, juce::UndoManager* undoManager);
    void setNodePosition(juce::ValueTree node, NodeInfo::Position nodePosition, juce::UndoManager* undoManager);
    void shiftNodes     (const std::unordered_set<int>& nodeIds, juce::Point<int> offset, juce::UndoManager* undoManager);

    void replaceState(const juce::ValueTree& restoredNodeMap, const juce::ValueTree& restoredTraversalMap);

    NodeInfo::Position getNodePosition(int nodeId) const;

    bool connectsToOtherTreeRoot(int parentNodeId, int childNodeId) const;

    [[nodiscard]] int allocateNodeId ();

    std::vector<int> nodeIdsBetween(int startNodeId, int endNodeId) const;

    static NodeInfo::Kind kindOf(const juce::ValueTree& node);

    static juce::String findNodeMapProblem(const juce::ValueTree& restoredNodeMap);

    struct ArrowOwnership
    {
        int ownerNodeId;
        int childNodeId;
    };

    juce::ValueTree nodeMap;

    EncapsulationOps encapsulation {*this};
    ArrowBindingOps  arrows        {*this};

    TraversalState traversals {*this};

    std::unordered_map<int, std::vector<int>> parentIdsOf;

    static constexpr int lowestNodeId             {1};
    static constexpr int highestNodeId            {std::numeric_limits<int>::max() - 1};

private:

    void setNodeLimitProperties(juce::ValueTree node, juce::UndoManager* undoManager);

    void valueTreeChildAdded  (juce::ValueTree& parent, juce::ValueTree& child) override;
    void valueTreeChildRemoved(juce::ValueTree& parent, juce::ValueTree& child, int childIndex) override;

    void indexNode  (const juce::ValueTree& node);
    void unindexNode(const juce::ValueTree& node);

    void linkParent  (int parentNodeId, int childNodeId);
    void unlinkParent(int parentNodeId, int childNodeId);

    juce::ValueTree addModulatorNode(juce::ValueTree parentNode, NodeInfo::Kind kind, int newNodeId, juce::UndoManager* undoManager);
    void            collectDescendants(std::vector<int>& spanNodeIds) const;
    std::unordered_map<int, int> searchParentLinks(int startNodeId, int endNodeId) const;

    std::unordered_map<int, juce::ValueTree> nodeIndex;

    int nodeIdIncrement = 0;
};
