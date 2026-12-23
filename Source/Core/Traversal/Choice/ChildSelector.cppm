export module SequenceTree.Core:ChildSelector;

import std;

import :GraphSnapshot;
import :NodeStateTable;
import :StepRandom;
import :TraversalRule;

/*
    ChildSelector decides which node a traversal visits next. The Walker records the current
    position. NodeStateTable supplies the counts that determine whether the traversal repeats a
    choice, returns to part of the graph or selects another child.

    A walker's sub-loops nest: SubLoopStack holds every sub-loop node the walk has entered and not
    finished, innermost last, so a sub-loop, a group loop or a stepped into tree inside another
    repeats on its own. A dead end repeats the innermost one, and an exhausted one gives way to the
    one around it.

    TraversalLogic and ModulatorWalk use ChildSelector to apply these rules as they move through
    the graph.
*/

export struct SubLoopStack
{
    static constexpr int capacity = 16;

    std::array<NodeInfo::Id, capacity> nodeIds {};

    int depth = 0;
};

export struct Walker
{
    std::optional<NodeInfo::Id> target {};
    std::optional<NodeInfo::Id> last {};
    std::optional<NodeInfo::Id> alternativeTarget {};
    std::optional<NodeInfo::Id> alternativeLast {};

    SubLoopStack subLoops {};
};

export enum class TraversalMode { Live, Preview };

export enum class Walk { Primary, Modulator };

export class ChildSelector
{
public:

    void advanceAlternative(const GraphSnapshot::NodeMap& nodes, Walker& walker, Walk walk, std::optional<NodeInfo::Id> parentId) noexcept [[clang::nonblocking]];
    void armSubLoop        (Walker& walker, const GraphSnapshot::Node& enteredNode, TraversalMode mode)                          noexcept [[clang::nonblocking]];

    [[nodiscard]] std::optional<NodeInfo::Id> chooseChild        (const GraphSnapshot::NodeMap& nodes, Walker& walker, NodeStateSlot countSlot, ChildPredicate isEligible) noexcept [[clang::nonblocking]];
    [[nodiscard]] std::optional<NodeInfo::Id> advanceSubRoot     (const GraphSnapshot::NodeMap& nodes, Walker& walker) noexcept [[clang::nonblocking]];
    [[nodiscard]] std::optional<NodeInfo::Id> selectNextChild    (const GraphSnapshot::NodeMap& nodes, std::optional<NodeInfo::Id> parentId, int parentCount, ChildPredicate isEligible) const noexcept [[clang::nonblocking]];
    [[nodiscard]] std::optional<NodeInfo::Id> selectTreeJumpChild(const GraphSnapshot::NodeMap& nodes, const Walker& walker, const GraphSnapshot::Node& host) const noexcept [[clang::nonblocking]];

    static const GraphSnapshot::Node* subLoopEntryFor(const GraphSnapshot::NodeMap& nodes, const Walker& walker, std::optional<NodeInfo::Id> leavingNodeId,
                                                      std::optional<NodeInfo::Id> chosenNodeId) noexcept [[clang::nonblocking]];

    static std::optional<int> subLoopIndex(const Walker& walker, NodeInfo::Id nodeId) noexcept [[clang::nonblocking]];

    static bool isModulatorChild  (NodeInfo::Kind kind) noexcept [[clang::nonblocking]];
    static bool isModulatorRoot   (NodeInfo::Kind kind) noexcept [[clang::nonblocking]];
    static bool isAdvanceableChild(NodeInfo::Kind kind) noexcept [[clang::nonblocking]];
    static bool isAudibleChild    (NodeInfo::Kind kind) noexcept [[clang::nonblocking]];
    static bool isRoot            (NodeInfo::Kind kind) noexcept [[clang::nonblocking]];
    static bool isTraversalFlag   (NodeInfo::Kind kind) noexcept [[clang::nonblocking]];

    NodeStateTable nodeState;

    TraversalInfo::Key traversalKey;

    StepRandom random;

private:

    void registerTrigger(const GraphSnapshot::NodeMap& nodes, NodeInfo::Id nodeId);
    void finishSubLoops (Walker& walker, int keptDepth) noexcept [[clang::nonblocking]];

    [[nodiscard]] std::optional<NodeInfo::Id> selectAlternative      (const GraphSnapshot::NodeMap& nodes, NodeInfo::Id hostId, Walk walk) noexcept [[clang::nonblocking]];
    [[nodiscard]] std::optional<NodeInfo::Id> selectSwitchNode       (const GraphSnapshot::NodeMap& nodes, NodeInfo::Id targetId);
    [[nodiscard]] std::optional<NodeInfo::Id> encapsulationLoopTarget(const GraphSnapshot::NodeMap& nodes, Walker& walker, NodeInfo::Id leavingNodeId, NodeInfo::Id chosenNodeId);

    static bool isAlternativeChild         (NodeInfo::Kind kind) noexcept [[clang::nonblocking]];
    static bool isAlternativeModulatorChild(NodeInfo::Kind kind) noexcept [[clang::nonblocking]];
};
