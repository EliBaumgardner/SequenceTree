module SequenceTree.Core;

void ChildSelector::advanceAlternative(const GraphSnapshot::NodeMap& nodes, Walker& walker, Walk walk, std::optional<NodeInfo::Id> parentId) noexcept [[clang::nonblocking]]
{
    const GraphSnapshot::Node* const parentNode = nodes.find(parentId);

    if (parentNode == nullptr) {
        walker.alternativeTarget.reset();

        return;
    }

    const NodeInfo::Id hostId = parentNode->nodeID;

    const AlternativeVoice currentVoice = nodeState.getVoice(hostId);

    const NodeInfo::Id* const currentAlternative = std::get_if<NodeInfo::Id>(&currentVoice);

    AlternativeVoice nextVoice = HostVoice {};

    if (! parentNode->alternativeRootId.has_value()) {
        nodeState.setVoice(hostId, NoVoiceChosen {});

        walker.alternativeTarget.reset();

        return;
    }

    if (std::holds_alternative<NoVoiceChosen>(currentVoice)) {
        nodeState.setVoice(hostId, HostVoice {});

        walker.alternativeTarget.reset();

        return;
    }

    if (currentAlternative != nullptr) {
        const GraphSnapshot::Node* const currentAltNode = nodes.find(*currentAlternative);

        if (currentAltNode != nullptr) {
            const int switchCountLimit = currentAltNode->switchCountLimit;
            const int switchCount      = nodeState.increment(NodeStateSlot::SwitchCount, *currentAlternative);

            if (switchCount < switchCountLimit && switchCountLimit > 1) {
                walker.alternativeTarget = *currentAlternative;

                return;
            }

            nodeState.set(NodeStateSlot::SwitchCount, *currentAlternative, 0);
        }
    }

    const std::optional<NodeInfo::Id> chosen = selectAlternative(nodes, hostId, walk);

    if (chosen.has_value()) {
        nextVoice = *chosen;
    }

    nodeState.setVoice(hostId, nextVoice);

    walker.alternativeTarget = chosen;
}

void ChildSelector::armSubLoop(Walker& walker, const GraphSnapshot::Node& enteredNode, TraversalMode mode) noexcept [[clang::nonblocking]]
{
    const bool nodeSubLoops = enteredNode.subLoopCountLimit != 1 && mode == TraversalMode::Live;
    const bool alreadyArmed = subLoopIndex(walker, enteredNode.nodeID).has_value();

    if (! nodeSubLoops || alreadyArmed || walker.subLoops.depth == SubLoopStack::capacity) {
        return;
    }

    walker.subLoops.nodeIds[static_cast<std::size_t>(walker.subLoops.depth)] = enteredNode.nodeID;
    walker.subLoops.depth++;

    nodeState.set(NodeStateSlot::SubRootCount, enteredNode.nodeID, 0);
}

std::optional<NodeInfo::Id> ChildSelector::chooseChild(const GraphSnapshot::NodeMap& nodes, Walker& walker, NodeStateSlot countSlot, ChildPredicate isEligible) noexcept [[clang::nonblocking]]
{
    if (! walker.target.has_value()) {
        return std::nullopt;
    }

    const NodeInfo::Id targetId = *walker.target;

    const std::optional<NodeInfo::Id> switchNodeId = selectSwitchNode(nodes, targetId);

    if (switchNodeId.has_value()) {
        return switchNodeId;
    }

    const int count = nodeState.increment(countSlot, targetId);

    const std::optional<NodeInfo::Id> chosenNodeId = selectNextChild(nodes, targetId, count, isEligible);

    nodeState.setChoice(NodeChoiceSlot::SwitchCandidate, targetId, chosenNodeId);
    nodeState.setChoice(NodeChoiceSlot::LastNode,        targetId, chosenNodeId);

    if (! chosenNodeId.has_value()) {
        return std::nullopt;
    }

    const std::optional<NodeInfo::Id> encapsulationEntryId = encapsulationLoopTarget(nodes, walker, targetId, *chosenNodeId);

    NodeInfo::Id enteredId = *chosenNodeId;

    if (encapsulationEntryId.has_value()) {
        enteredId = *encapsulationEntryId;
    }

    registerTrigger(nodes, enteredId);

    return enteredId;
}

std::optional<NodeInfo::Id> ChildSelector::advanceSubRoot(const GraphSnapshot::NodeMap& nodes, Walker& walker) noexcept [[clang::nonblocking]]
{
    while (walker.subLoops.depth > 0) {
        const int innermostDepth = walker.subLoops.depth - 1;

        const NodeInfo::Id subRootId = walker.subLoops.nodeIds[static_cast<std::size_t>(innermostDepth)];

        const GraphSnapshot::Node* const subRoot = nodes.find(subRootId);

        if (subRoot != nullptr) {
            const int subRootLimit = subRoot->subLoopCountLimit;
            const int subRootCount = nodeState.increment(NodeStateSlot::SubRootCount, subRootId);

            if (subRootLimit == 0 || subRootCount < subRootLimit) {
                return subRootId;
            }
        }

        finishSubLoops(walker, innermostDepth);
    }

    return std::nullopt;
}

std::optional<NodeInfo::Id> ChildSelector::selectNextChild(const GraphSnapshot::NodeMap& nodes, std::optional<NodeInfo::Id> parentId, int parentCount,
                                                           ChildPredicate isEligible) const noexcept [[clang::nonblocking]]
{
    const GraphSnapshot::Node* const parentNode = nodes.find(parentId);

    if (parentNode == nullptr) {
        return std::nullopt;
    }

    const RuleContext context { nodes, *parentNode, parentCount, traversalKey, isEligible, nodeState, random.stepDraw() };

    return TraversalRule::selectChild(context);
}

std::optional<NodeInfo::Id> ChildSelector::selectTreeJumpChild(const GraphSnapshot::NodeMap& nodes, const Walker& walker, const GraphSnapshot::Node& host) const noexcept [[clang::nonblocking]]
{
    const GraphSnapshot::Node*       parent            = &host;
    const GraphSnapshot::Node* const voicedAlternative = nodes.find(walker.alternativeTarget);

    if (voicedAlternative != nullptr) {
        parent = voicedAlternative;
    }

    const int parentCount = nodeState.get(NodeStateSlot::Count, parent->nodeID) + 1;

    const int jumpDraw = random.drawFor(parent->nodeID, StepRandom::Draw::TreeJump);

    const RuleContext context { nodes, *parent, parentCount, traversalKey, &isRoot, nodeState, jumpDraw, ArrowUse::TreeJump };

    return TraversalRule::selectChild(context);
}

const GraphSnapshot::Node* ChildSelector::subLoopEntryFor(const GraphSnapshot::NodeMap& nodes, const Walker& walker, std::optional<NodeInfo::Id> leavingNodeId,
                                                          std::optional<NodeInfo::Id> chosenNodeId) noexcept [[clang::nonblocking]]
{
    const GraphSnapshot::Node* const leavingNode = nodes.find(leavingNodeId);

    if (leavingNode == nullptr) {
        return nullptr;
    }

    const std::optional<NodeInfo::Id> entryId = leavingNode->encapsulationEntryId;

    if (! entryId.has_value() || ! subLoopIndex(walker, *entryId).has_value()) {
        return nullptr;
    }

    const GraphSnapshot::Node* const chosenNode = nodes.find(chosenNodeId);

    if (chosenNode != nullptr && chosenNode->encapsulationEntryId == entryId) {
        return nullptr;
    }

    return nodes.find(entryId);
}

std::optional<int> ChildSelector::subLoopIndex(const Walker& walker, NodeInfo::Id nodeId) noexcept [[clang::nonblocking]]
{
    for (int index = 0; index < walker.subLoops.depth; ++index) {
        if (walker.subLoops.nodeIds[static_cast<std::size_t>(index)] == nodeId) {
            return index;
        }
    }

    return std::nullopt;
}

bool ChildSelector::isModulatorChild(NodeInfo::Kind kind) noexcept [[clang::nonblocking]]
{
    return NodeInfo::kindTraits[kind].isModulatorChild;
}

bool ChildSelector::isModulatorRoot(NodeInfo::Kind kind) noexcept [[clang::nonblocking]]
{
    return kind == NodeInfo::Kind::ModulatorRoot;
}

bool ChildSelector::isAdvanceableChild(NodeInfo::Kind kind) noexcept [[clang::nonblocking]]
{
    return NodeInfo::kindTraits[kind].isAdvanceable;
}

bool ChildSelector::isAudibleChild(NodeInfo::Kind kind) noexcept [[clang::nonblocking]]
{
    return NodeInfo::kindTraits[kind].isAudibleChild;
}

bool ChildSelector::isRoot(NodeInfo::Kind kind) noexcept [[clang::nonblocking]]
{
    return kind == NodeInfo::Kind::Root;
}

bool ChildSelector::isTraversalFlag(NodeInfo::Kind kind) noexcept [[clang::nonblocking]]
{
    return kind == NodeInfo::Kind::TraversalFlag;
}

void ChildSelector::registerTrigger(const GraphSnapshot::NodeMap& nodes, NodeInfo::Id nodeId)
{
    const GraphSnapshot::Node* const node = nodes.find(nodeId);

    if (node == nullptr) {
        return;
    }

    if (node->triggerLimit <= 0) {
        return;
    }

    nodeState.increment(NodeStateSlot::Trigger, nodeId);
}

void ChildSelector::finishSubLoops(Walker& walker, int keptDepth) noexcept [[clang::nonblocking]]
{
    for (int index = keptDepth; index < walker.subLoops.depth; ++index) {
        nodeState.set(NodeStateSlot::SubRootCount, walker.subLoops.nodeIds[static_cast<std::size_t>(index)], 0);
    }

    walker.subLoops.depth = keptDepth;
}

std::optional<NodeInfo::Id> ChildSelector::selectAlternative(const GraphSnapshot::NodeMap& nodes, NodeInfo::Id hostId, Walk walk) noexcept [[clang::nonblocking]]
{
    const AlternativeVoice currentVoice = nodeState.getVoice(hostId);

    const NodeInfo::Id* const currentAlternative = std::get_if<NodeInfo::Id>(&currentVoice);

    const int alternativeDraw = random.drawFor(hostId, StepRandom::Draw::Alternative);

    ChildPredicate isAlternative = &isAlternativeChild;

    NodeStateSlot countSlot = NodeStateSlot::Count;

    NodeInfo::Id selectingId = hostId;

    std::optional<NodeInfo::Id> chosen;

    int count = 0;

    if (walk == Walk::Modulator) {
        isAlternative = &isAlternativeModulatorChild;
        countSlot     = NodeStateSlot::ModulatorCount;
    }

    if (currentAlternative == nullptr) {
        count = nodeState.get(countSlot, hostId) + 1;
    }
    else {
        count       = nodeState.increment(countSlot, *currentAlternative);
        selectingId = *currentAlternative;
    }

    const GraphSnapshot::Node* const selectingNode = nodes.find(selectingId);

    if (selectingNode != nullptr) {
        chosen = TraversalRule::selectChild({ nodes, *selectingNode, count, traversalKey, isAlternative, nodeState, alternativeDraw });
    }

    if (currentAlternative != nullptr) {
        nodeState.setChoice(NodeChoiceSlot::LastNode, *currentAlternative, chosen);
    }

    return chosen;
}

std::optional<NodeInfo::Id> ChildSelector::selectSwitchNode(const GraphSnapshot::NodeMap& nodes, NodeInfo::Id targetId)
{
    const std::optional<NodeInfo::Id> switchCandidate = nodeState.getChoice(NodeChoiceSlot::SwitchCandidate, targetId);

    if (! switchCandidate.has_value()) {
        return std::nullopt;
    }

    const int switchCount = nodeState.increment(NodeStateSlot::SwitchCount, targetId);

    const GraphSnapshot::Node* const switchEntry = nodes.find(switchCandidate);

    if (switchEntry == nullptr) {
        return std::nullopt;
    }

    const int switchCountLimit = switchEntry->switchCountLimit;

    if (switchCount < switchCountLimit && switchCountLimit > 1) {
        return switchEntry->nodeID;
    }

    nodeState.set(NodeStateSlot::SwitchCount, targetId, 0);

    return std::nullopt;
}

std::optional<NodeInfo::Id> ChildSelector::encapsulationLoopTarget(const GraphSnapshot::NodeMap& nodes, Walker& walker, NodeInfo::Id leavingNodeId, NodeInfo::Id chosenNodeId)
{
    const GraphSnapshot::Node* const entryNode = subLoopEntryFor(nodes, walker, leavingNodeId, chosenNodeId);

    if (entryNode == nullptr) {
        return std::nullopt;
    }

    const NodeInfo::Id entryId = entryNode->nodeID;

    const std::optional<int> entryDepth = subLoopIndex(walker, entryId);

    const int subLoopLimit = entryNode->subLoopCountLimit;

    if (! entryDepth.has_value()) {
        return std::nullopt;
    }

    const int subLoopCount = nodeState.increment(NodeStateSlot::SubRootCount, entryId);

    if (subLoopLimit > 0 && subLoopCount >= subLoopLimit) {
        finishSubLoops(walker, *entryDepth);

        return std::nullopt;
    }

    const int innerDepth = *entryDepth + 1;

    finishSubLoops(walker, innerDepth);

    return entryId;
}

bool ChildSelector::isAlternativeChild(NodeInfo::Kind kind) noexcept [[clang::nonblocking]]
{
    return kind == NodeInfo::Kind::Alternative;
}

bool ChildSelector::isAlternativeModulatorChild(NodeInfo::Kind kind) noexcept [[clang::nonblocking]]
{
    return kind == NodeInfo::Kind::AlternativeModulator;
}
