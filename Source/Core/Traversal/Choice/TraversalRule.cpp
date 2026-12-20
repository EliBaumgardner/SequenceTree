module SequenceTree.Core;

import std;

const GraphSnapshot::Node* RuleContext::eligibleChild(NodeInfo::Id childId) const noexcept [[clang::nonblocking]]
{
    const GraphSnapshot::Connection* const connection = parent.findConnection(childId);

    const bool isTreeJumpChild = connection != nullptr && connection->isTreeJump;

    if (isTreeJumpChild && !allowTreeJumpChildren) {
        return nullptr;
    }

    if (connection != nullptr && connection->isCrossRoot) {
        return nullptr;
    }

    const GraphSnapshot::Node* const childNode = nodes.find(childId);

    if (childNode == nullptr) {
        return nullptr;
    }

    const GraphSnapshot::Node& child = *childNode;

    if (!isEligible(child.nodeType)) {
        return nullptr;
    }

    if (child.countLimit <= 0) {
        return nullptr;
    }

    if (child.triggerLimit > 0) {
        if (stateOf(NodeStateSlot::Trigger, childId) >= child.triggerLimit) {
            return nullptr;
        }
    }

    if (!isTreeJumpChild && connection != nullptr && connection->duration == 0) {
        return nullptr;
    }

    if (connection != nullptr) {
        const std::vector<TraversalInfo::Key>& disabled = connection->disabledTraversals;

        if (std::ranges::find(disabled, traversalKey) != disabled.end()) {
            return nullptr;
        }
    }

    return &child;
}

int RuleContext::stateOf(NodeStateSlot slot, NodeInfo::Id nodeId) const noexcept [[clang::nonblocking]]
{
    for (const NodeStateWrite& write : pendingWrites) {
        if (write.slot == slot && write.nodeId == nodeId) {
            return write.value;
        }
    }

    return nodeState.get(slot, nodeId);
}

std::optional<std::size_t> TraversalRule::selectDanglingArrow(const GraphSnapshot::Node& node, int count, const TraversalInfo::Key& traversalKey) noexcept [[clang::nonblocking]]
{
    std::optional<std::size_t> chosen;

    int maxLimit = 0;

    for (std::size_t index = 0; index < node.danglingArrows.size(); ++index) {
        const GraphSnapshot::Node::DanglingArrow& dangling = node.danglingArrows[index];

        if (dangling.duration <= 0 || dangling.countLimit <= 0) {
            continue;
        }

        const std::vector<TraversalInfo::Key>& disabled = dangling.disabledTraversals;

        if (std::ranges::find(disabled, traversalKey) != disabled.end()) {
            continue;
        }

        if (count % dangling.countLimit == 0 && dangling.countLimit > maxLimit) {
            chosen   = index;
            maxLimit = dangling.countLimit;
        }
    }

    return chosen;
}

std::optional<NodeInfo::Id> TraversalRule::selectChild(const RuleContext& context) noexcept [[clang::nonblocking]]
{
    WeightedPick weightedPick;

    for (const GraphSnapshot::Connection& connection : context.parent.connections) {
        const GraphSnapshot::Node* child = context.eligibleChild(connection.childId);

        if (child == nullptr) {
            continue;
        }

        if (context.parentCount % child->countLimit != 0) {
            continue;
        }

        weightedPick.tally(child->countLimit, child->probability);
    }

    if (! weightedPick.draw(context.randomValue)) {
        return std::nullopt;
    }

    for (const GraphSnapshot::Connection& connection : context.parent.connections) {
        const GraphSnapshot::Node* child = context.eligibleChild(connection.childId);

        if (child == nullptr) {
            continue;
        }

        if (context.parentCount % child->countLimit != 0) {
            continue;
        }

        if (weightedPick.accepts(child->countLimit, child->probability)) {
            return connection.childId;
        }
    }

    return std::nullopt;
}
