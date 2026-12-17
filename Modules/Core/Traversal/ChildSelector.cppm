export module SequenceTree.Core:ChildSelector;

import SequenceTree.Standard;

import :GraphSnapshot;
import :NodeStateTable;
import :TraversalRule;

/*
    ChildSelector decides which node a traversal visits next. The Walker records the current
    position. NodeStateTable supplies the counts that determine whether the traversal repeats a
    choice, returns to part of the graph or selects another child.

    TraversalLogic and ModulatorWalk use ChildSelector to apply these rules as they move through
    the graph.
*/

export struct Walker
{
    int target            = -1;
    int last              = -1;
    int subRootNode       = -1;
    int alternativeTarget = -1;
    int alternativeLast   = -1;
};

export enum class TraversalMode { Live, Preview };

export enum class Walk { Primary, Modulator };

export class ChildSelector
{
public:

    void advanceAlternative(const GraphSnapshot::NodeMap& nodes, Walker& walker, Walk walk, int parentId) noexcept [[clang::nonblocking]];
    void armSubLoop        (Walker& walker, const GraphSnapshot::Node& enteredNode, TraversalMode mode)   noexcept [[clang::nonblocking]];

    [[nodiscard]] int chooseChild        (const GraphSnapshot::NodeMap& nodes, Walker& walker, NodeStateSlot countSlot, ChildPredicate isEligible) noexcept [[clang::nonblocking]];
    [[nodiscard]] int advanceSubRoot     (const GraphSnapshot::NodeMap& nodes, Walker& walker) noexcept [[clang::nonblocking]];
    [[nodiscard]] int selectNextChild    (const GraphSnapshot::NodeMap& nodes, int parentId, int parentCount, ChildPredicate isEligible) const noexcept [[clang::nonblocking]];
    [[nodiscard]] int selectTreeJumpChild(const GraphSnapshot::NodeMap& nodes, const Walker& walker, const GraphSnapshot::Node& host)    const noexcept [[clang::nonblocking]];

    static const GraphSnapshot::Node* subLoopEntryFor(const GraphSnapshot::NodeMap& nodes, const Walker& walker, int leavingNodeId, int chosenNodeId) noexcept [[clang::nonblocking]];

    static bool isModulatorChild  (NodeInfo::Kind kind) noexcept [[clang::nonblocking]];
    static bool isAdvanceableChild(NodeInfo::Kind kind) noexcept [[clang::nonblocking]];
    static bool isAudibleChild    (NodeInfo::Kind kind) noexcept [[clang::nonblocking]];

    NodeStateTable nodeState;

    TraversalInfo::Key traversalKey;

    unsigned int selectionRandom = 1;

private:

    void selectSwitchNode(const GraphSnapshot::NodeMap& nodes, int targetId, int& chosenNodeId);
    void registerTrigger (const GraphSnapshot::NodeMap& nodes, int nodeId);

    [[nodiscard]] int encapsulationLoopTarget(const GraphSnapshot::NodeMap& nodes, Walker& walker, int leavingNodeId, int chosenNodeId);

    static bool isAlternativeChild         (NodeInfo::Kind kind) noexcept [[clang::nonblocking]];
    static bool isAlternativeModulatorChild(NodeInfo::Kind kind) noexcept [[clang::nonblocking]];
    static bool isTreeJumpChild            (NodeInfo::Kind kind) noexcept [[clang::nonblocking]];
};
