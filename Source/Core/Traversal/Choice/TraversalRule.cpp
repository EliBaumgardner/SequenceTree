module SequenceTree.Core;

const GraphSnapshot::Node* RuleContext::eligibleChild(const GraphSnapshot::Connection& connection) const noexcept [[clang::nonblocking]]
{
    const std::vector<TraversalInfo::Key>& disabled = connection.disabledTraversals;

    const bool isChordArrow = connection.duration == 0;

    bool isRightArrow = true;

    switch (arrowUse) {
        case ArrowUse::Step:      isRightArrow = ! connection.isTreeJump && ! connection.isCrossRoot && ! isChordArrow; break;
        case ArrowUse::TreeJump:  isRightArrow = connection.isTreeJump && ! connection.isCrossRoot;                     break;
        case ArrowUse::CrossRoot: isRightArrow = connection.isCrossRoot;                                                break;
        case ArrowUse::Attached:                                                                                        break;
    }

    if (! isRightArrow || std::ranges::find(disabled, traversalKey) != disabled.end()) {
        return nullptr;
    }

    const GraphSnapshot::Node* const child = nodes.find(connection.childId);

    if (child == nullptr || ! isEligible(child->nodeType) || child->countLimit < NodeInfo::minimumCountLimit) {
        return nullptr;
    }

    if (child->triggerLimit > 0 && stateOf(NodeStateSlot::Trigger, child->nodeID) >= child->triggerLimit) {
        return nullptr;
    }

    return child;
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

        if (dangling.duration <= 0 || dangling.countLimit < NodeInfo::minimumCountLimit) {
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
        const GraphSnapshot::Node* child = context.eligibleChild(connection);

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
        const GraphSnapshot::Node* child = context.eligibleChild(connection);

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

const GraphSnapshot::Node* TraversalRule::voicedAlternative(const GraphSnapshot::NodeMap& nodes, const NodeStateTable& nodeState, NodeInfo::Id hostId) noexcept [[clang::nonblocking]]
{
    const AlternativeVoice voice = nodeState.getVoice(hostId);

    const NodeInfo::Id* const alternativeId = std::get_if<NodeInfo::Id>(&voice);

    if (alternativeId == nullptr) {
        return nullptr;
    }

    return nodes.find(*alternativeId);
}
