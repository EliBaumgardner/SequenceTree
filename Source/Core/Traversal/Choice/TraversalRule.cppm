export module SequenceTree.Core:TraversalRule;

import std;

import :GraphSnapshot;
import :NodeStateTable;

/*
    TraversalRule chooses the next child when a traversal script leaves the choice to
    SequenceTree. ChildSelector supplies the current node and the counts for this traversal.

    TraversalRule::selectChild checks which arrows are available on this visit. For example, a
    child with a count limit of three can be selected every third visit to the parent. Of the
    eligible children, those with the highest count limit enter the random draw. WeightedPick uses
    their probabilities to choose among them.

    RuleContext::stateOf reads a count from RuleContext::pendingWrites before the traversal's
    stored counts, so a script's look-ahead sees the trigger counts it changed itself.
*/

export using ChildPredicate = bool (*)(NodeInfo::Kind) noexcept [[clang::nonblocking]];

export struct RuleContext
{
    const GraphSnapshot::NodeMap& nodes;
    const GraphSnapshot::Node&  parent;

    int parentCount;

    TraversalInfo::Key   traversalKey;
    ChildPredicate isEligible;

    const NodeStateTable& nodeState;

    int randomValue;

    bool allowTreeJumpChildren = false;

    std::span<const NodeStateWrite> pendingWrites {};

    [[nodiscard]] const GraphSnapshot::Node* eligibleChild(NodeInfo::Id childId)                    const noexcept [[clang::nonblocking]];
    [[nodiscard]] int                        stateOf      (NodeStateSlot slot, NodeInfo::Id nodeId) const noexcept [[clang::nonblocking]];
};

export namespace TraversalRule
{
    [[nodiscard]] std::optional<std::size_t>  selectDanglingArrow(const GraphSnapshot::Node& node, int count, const TraversalInfo::Key& traversalKey) noexcept [[clang::nonblocking]];
    [[nodiscard]] std::optional<NodeInfo::Id> selectChild        (const RuleContext& context)                                                         noexcept [[clang::nonblocking]];
}
