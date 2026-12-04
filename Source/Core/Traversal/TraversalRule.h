#pragma once

#include "Core/Model/GraphSnapshot.h"
#include "NodeStateTable.h"

/*
    The policy for where a traversal goes next: given a node, a rule picks which child the walk
    moves to, and which dangling arrow it follows. Every rule chooses from the same children. Before
    it chooses, arrows into another tree's root are ruled out, and so are jumps to another tree
    unless allowed, arrows of zero length, children whose limit is used up, the wrong kind of node
    for this walk, and arrows switched off for this traversal.

    The built-in rule keeps the children whose count limit divides evenly into the parent's count,
    takes those with the highest limit and picks one at random, weighted by probability; if their
    probabilities add up to less than 100 it may pick none. TraversalLogic asks it at every step
    unless a script makes the choice.
*/

using ChildPredicate = bool (*)(NodeInfo::Kind) noexcept [[clang::nonblocking]];

struct RuleContext
{
    const GraphSnapshot::NodeMap& nodes;
    const GraphSnapshot::Node&  parent;

    int parentCount;

    TraversalInfo::Key   traversalKey;
    ChildPredicate isEligible;

    const NodeStateTable& nodeState;

    int randomValue;

    bool allowTreeJumpChildren = false;

    [[nodiscard]] const GraphSnapshot::Node* eligibleChild(int childId) const noexcept [[clang::nonblocking]];
};

class TraversalRule
{
public:

    virtual ~TraversalRule() = default;

    [[nodiscard]] virtual int selectChild        (const RuleContext& context) const noexcept [[clang::nonblocking]] = 0;
    [[nodiscard]] virtual int selectDanglingArrow(const GraphSnapshot::Node& node, int count, const TraversalInfo::Key& traversalKey) const noexcept [[clang::nonblocking]];
};

class NativeTraversalRule : public TraversalRule
{
public:

    [[nodiscard]] int selectChild(const RuleContext& context) const noexcept [[clang::nonblocking]] override;
    static const NativeTraversalRule& instance ();
};
