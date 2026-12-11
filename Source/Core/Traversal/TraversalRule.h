#pragma once

#include "Core/Model/GraphSnapshot.h"
#include "NodeStateTable.h"

/*
    The built-in choice of where a traversal goes next: given a node, which child the walk moves
    to, and which dangling arrow it follows. A script that makes the choice instead chooses from
    the same children. Before a child can be chosen, arrows into another tree's root are ruled out,
    and so are jumps to another tree unless allowed, arrows of zero length, children whose limit is
    used up, the wrong kind of node for this walk, and arrows switched off for this traversal.

    The choice keeps the children whose count limit divides evenly into the parent's count, takes
    those with the highest limit and picks one at random, weighted by probability; if their
    probabilities add up to less than 100 it may pick none. A walk's ChildSelector asks for it at
    every step unless a script makes the choice.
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

namespace TraversalRule
{
    [[nodiscard]] int selectDanglingArrow(const GraphSnapshot::Node& node, int count, const TraversalInfo::Key& traversalKey) noexcept [[clang::nonblocking]];
    [[nodiscard]] int selectChild        (const RuleContext& context)                                                         noexcept [[clang::nonblocking]];
}
