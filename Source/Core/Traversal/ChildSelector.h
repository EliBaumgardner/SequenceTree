#pragma once

#include "Core/Model/GraphSnapshot.h"
#include "NodeStateTable.h"
#include "TraversalRule.h"

/*
    The counting rules behind each step of a walk: given the node a traversal is on, it picks the
    child the walk moves to next and keeps every count that choice depends on. Besides asking the
    traversal rule for a child, it carries the graph's repeat structures: a chosen child kept for as
    many visits as its switch limit, an alternative that plays in place of its host, a sub-loop node
    the walk returns to instead of the root for as many times as its limit, a group the walk goes
    round again before it leaves, children that may be chosen only a limited number of times, and
    the choice of which other tree to jump to. A Walker is the position of one walk: the node it is
    on, the one before, the sub-loop it is in and the alternative playing.

    TraversalLogic owns one per traversal, holding that traversal's counts, and ModulatorWalk steps
    the modulator walk through the same one. It runs on the audio thread and never allocates.
*/

struct Walker
{
    int target            = -1;
    int last              = -1;
    int subRootNode       = -1;
    int alternativeTarget = -1;
    int alternativeLast   = -1;
};


enum class TraversalMode { Live, Preview };

enum class Walk { Primary, Modulator };

class ChildSelector
{
public:

    void advanceAlternative(const GraphSnapshot::NodeMap& nodes, Walker& walker, Walk walk, int parentId) noexcept [[clang::nonblocking]];
    void armSubLoop        (Walker& walker, const GraphSnapshot::Node& enteredNode, TraversalMode mode) noexcept [[clang::nonblocking]];

    [[nodiscard]] int chooseChild        (const GraphSnapshot::NodeMap& nodes, Walker& walker, NodeStateSlot countSlot, ChildPredicate isEligible) noexcept [[clang::nonblocking]];
    [[nodiscard]] int advanceSubRoot     (const GraphSnapshot::NodeMap& nodes, Walker& walker) noexcept [[clang::nonblocking]];
    [[nodiscard]] int selectNextChild    (const GraphSnapshot::NodeMap& nodes, int parentId, int parentCount, ChildPredicate isEligible) const noexcept [[clang::nonblocking]];
    [[nodiscard]] int selectTreeJumpChild(const GraphSnapshot::NodeMap& nodes, const Walker& walker, const GraphSnapshot::Node& host) const noexcept [[clang::nonblocking]];

    static const GraphSnapshot::Node* subLoopEntryFor(const GraphSnapshot::NodeMap& nodes, const Walker& walker, int leavingNodeId, int chosenNodeId) noexcept [[clang::nonblocking]];

    static bool isModulatorChild  (NodeInfo::Kind kind) noexcept [[clang::nonblocking]];
    static bool isAdvanceableChild(NodeInfo::Kind kind) noexcept [[clang::nonblocking]];
    static bool isAudibleChild    (NodeInfo::Kind kind) noexcept [[clang::nonblocking]];

    NodeStateTable nodeState;

    TraversalInfo::Key traversalKey;

    unsigned int selectionRandom = 1;

    const TraversalRule* rule = &NativeTraversalRule::instance();

private:

    void selectSwitchNode(const GraphSnapshot::NodeMap& nodes, int targetId, int& chosenNodeId);
    void registerTrigger (const GraphSnapshot::NodeMap& nodes, int nodeId);

    [[nodiscard]] int encapsulationLoopTarget(const GraphSnapshot::NodeMap& nodes, Walker& walker, int leavingNodeId, int chosenNodeId);

    static bool isAlternativeChild         (NodeInfo::Kind kind) noexcept [[clang::nonblocking]];
    static bool isAlternativeModulatorChild(NodeInfo::Kind kind) noexcept [[clang::nonblocking]];
    static bool isTreeJumpChild            (NodeInfo::Kind kind) noexcept [[clang::nonblocking]];
};
