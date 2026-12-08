#pragma once

#include "Core/Model/NodeInfo.h"
#include "Core/Model/ArrowInfo.h"
#include "ArrowBindingOps.h"
#include "EncapsulationOps.h"
#include "TraversalState.h"

#include <juce_data_structures/juce_data_structures.h>

#include <limits>
#include <unordered_map>
#include <vector>

/*
    The owner of the graph: the saved document that the canvas, the audio model and the patch file
    are all built from. It holds every node (root, node, alternative, modulator, traversal flag or
    group) with its position, limits and notes, and each node's arrows to its children. Every edit
    to the graph goes through it or the parts it owns (groups, arrows, traversals), so ids and
    parent links stay consistent, and moving a node also updates the arrows the move affects. It
    keeps an index of nodes and their parents, which undo, redo and paste keep current, and checks a
    saved graph before it is loaded.

    The processor owns it, and it is used on the message thread only.
*/

class GraphState : public juce::ValueTree::Listener {

public:

    GraphState();
    ~GraphState() override;

    juce::ValueTree addRootNode         (juce::UndoManager* undoManager);
    juce::ValueTree addChildNode        (int parentNodeId, const juce::Identifier& nodeType, juce::UndoManager* undoManager);
    juce::ValueTree addTraversalFlagNode(int parentNodeId, juce::UndoManager* undoManager);

    juce::ValueTree addModulator(int parentNodeId, NodeInfo::Kind kind, juce::UndoManager* undoManager);

    juce::ValueTree getNode      (int nodeId) const;
    juce::ValueTree getNodeParent(int nodeId) const;
    juce::ValueTree getMidiNotes (int nodeId) const;
    juce::ValueTree getConnection(int parentNodeId, int childNodeId) const;

    void connectNodes   (int parentNodeId, int childNodeId, juce::UndoManager* undoManager);
    void disconnectNodes(int parentNodeId, int childNodeId, juce::UndoManager* undoManager);
    void removeNode     (int nodeId, juce::UndoManager* undoManager);

    void addMidiNote    (int nodeId, NodeInfo::Note note, juce::UndoManager* undoManager);
    void setNodeColour  (int nodeId, const juce::String& colourText, juce::UndoManager* undoManager);
    void setNodePosition(juce::ValueTree node, NodeInfo::Position nodePosition, juce::UndoManager* undoManager);

    void replaceState(const juce::ValueTree& restoredNodeMap, const juce::ValueTree& restoredTraversalMap);

    NodeInfo::Position getNodePosition(int nodeId) const;

    bool connectsToOtherTreeRoot(int parentNodeId, int childNodeId) const;

    [[nodiscard]] int allocateNodeId ();

    std::vector<int> nodeIdsBetween(int startNodeId, int endNodeId) const;

    static NodeInfo::Kind kindOf(const juce::ValueTree& node);

    static juce::String findNodeMapProblem(const juce::ValueTree& restoredNodeMap);

    juce::ValueTree nodeMap;

    EncapsulationOps encapsulation {*this};
    ArrowBindingOps  arrows        {*this};

    TraversalState traversals {*this};

    std::unordered_map<int, std::vector<int>> parentIdsOf;

    static constexpr int defaultSwitchCountLimit  {1};
    static constexpr int defaultNodeCountLimit    {1};
    static constexpr int defaultTriggerLimit      {0};
    static constexpr int defaultSubLoopCountLimit {1};
    static constexpr int defaultRootLoopLimit     {0};
    static constexpr int defaultRepeatValue       {1};
    static constexpr int defaultProbability       {100};
    static constexpr int defaultModAmount         {0};
    static constexpr int defaultMidiChannel       {1};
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
