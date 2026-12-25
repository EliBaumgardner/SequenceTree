export module SequenceTree.Core:TraversalRule;

import std;

import :GraphSnapshot;
import :NodeStateTable;

/*
    TraversalRule chooses a branch for a voice using SequenceTree's built-in count and probability
    rules. A branch with a count limit of four qualifies on every fourth choice at its parent.
    Only branches with the highest qualifying limit enter the weighted draw, which can also leave
    the voice with no branch.
*/

export using ChildPredicate = bool (*)(NodeInfo::Kind) noexcept [[clang::nonblocking]];

export enum class ArrowUse { Step, TreeJump, CrossRoot, Attached };

export struct RuleContext
{
    const GraphSnapshot::NodeMap& nodes;
    const GraphSnapshot::Node&  parent;

    int parentCount;

    TraversalInfo::Key   traversalKey;
    ChildPredicate isEligible;

    const NodeStateTable& nodeState;

    int randomValue;

    ArrowUse arrowUse = ArrowUse::Step;

    std::span<const NodeStateWrite> pendingWrites {};

    [[nodiscard]] const GraphSnapshot::Node* eligibleChild(const GraphSnapshot::Connection& connection) const noexcept [[clang::nonblocking]];
    [[nodiscard]] int                        stateOf      (NodeStateSlot slot, NodeInfo::Id nodeId)     const noexcept [[clang::nonblocking]];
};

export namespace TraversalRule
{
    [[nodiscard]] std::optional<std::size_t>  selectDanglingArrow(const GraphSnapshot::Node& node, int count, const TraversalInfo::Key& traversalKey) noexcept [[clang::nonblocking]];
    [[nodiscard]] std::optional<NodeInfo::Id> selectChild        (const RuleContext& context)                                                         noexcept [[clang::nonblocking]];

    [[nodiscard]] const GraphSnapshot::Node* voicedAlternative(const GraphSnapshot::NodeMap& nodes, const NodeStateTable& nodeState, NodeInfo::Id hostId) noexcept [[clang::nonblocking]];
}
