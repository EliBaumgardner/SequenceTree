module SequenceTree.Core;

import std;

void ModulatorWalk::activate(NodeInfo::Id rootId, NodeInfo::Id hostId)
{
    gate.activeRootId = rootId;
    gate.hostId       = hostId;
    gate.repeatCount  = 0;

    walker         = { .target = rootId };
    decidedRestart = false;

    decidedTarget.reset();
}

void ModulatorWalk::deactivate()
{
    gate   = {};
    walker = {};

    decidedTarget.reset();

    decidedRestart = false;
}

void ModulatorWalk::decide(const GraphSnapshot::NodeMap& nodes, ChildSelector& selector, TraversalMode mode, std::optional<ScriptChoice> scriptChoice) noexcept [[clang::nonblocking]]
{
    std::optional<NodeInfo::Id> chosen;

    decidedRestart = false;

    if (scriptChoice.has_value()) {
        if (nodes.find(scriptChoice->nodeId) != nullptr) {
            chosen = scriptChoice->nodeId;
        }
    }
    else {
        chosen = selector.chooseChild(nodes, walker, NodeStateSlot::ModulatorCount, &ChildSelector::isModulatorChild);
    }

    if (! chosen.has_value()) {
        decidedRestart = true;
        decidedTarget  = gate.activeRootId;

        const std::optional<NodeInfo::Id> subRootTarget = selector.advanceSubRoot(nodes, walker);

        if (subRootTarget.has_value()) {
            decidedTarget = subRootTarget;
        }

        const GraphSnapshot::Node* const restartNode = nodes.find(decidedTarget);

        if (restartNode != nullptr && restartNode->encapsulationEntryId == restartNode->nodeID) {
            selector.armSubLoop(walker, *restartNode, mode);
        }

        return;
    }

    decidedTarget = chosen;

    const GraphSnapshot::Node* const chosenNode = nodes.find(chosen);

    if (chosenNode != nullptr && ! scriptChoice.has_value()) {
        selector.armSubLoop(walker, *chosenNode, mode);
    }
}

ModulatorWalk::Change ModulatorWalk::followMainWalk(const GraphSnapshot::NodeMap& nodes, ChildSelector& selector, const GraphSnapshot::Node& enteredNode,
                                                    bool isPrimaryRepeat) noexcept [[clang::nonblocking]]
{
    const std::optional<NodeInfo::Id> triggeredRootId = findActiveModulatorRoot(nodes, selector, enteredNode.nodeID);

    const bool isHost       = enteredNode.nodeID == gate.hostId;
    const bool isDescendant = isDescendantOf(nodes, enteredNode.nodeID, gate.hostId);

    bool advancesOnHost = false;

    std::optional<NodeInfo::Id> repeatSourceId = walker.target;

    int modulatorRepeatValue = 1;

    if (triggeredRootId.has_value()) {
        activate(*triggeredRootId, enteredNode.nodeID);

        selector.advanceAlternative(nodes, walker, Walk::Modulator, walker.target);

        return Change::Started;
    }

    if (! isActive()) {
        return Change::None;
    }

    if (! isHost && ! isDescendant) {
        deactivate();

        return Change::Stopped;
    }

    if (isHost) {
        const GraphSnapshot::Connection* const modRootConnection = enteredNode.findConnection(*gate.activeRootId);

        if (modRootConnection != nullptr && ! modRootConnection->isSynced) {
            advancesOnHost = true;
        }
    }

    if ((! isDescendant && ! advancesOnHost) || isPrimaryRepeat) {
        return Change::None;
    }

    if (walker.alternativeTarget.has_value()) {
        repeatSourceId = walker.alternativeTarget;
    }

    const GraphSnapshot::Node* const repeatSource = nodes.find(repeatSourceId);

    if (repeatSource != nullptr) {
        modulatorRepeatValue = repeatSource->repeatValue;
    }

    if (! tickRepeat(modulatorRepeatValue)) {
        return Change::None;
    }

    const bool advances  = decidedTarget.has_value();
    const bool restarted = step();

    if (advances) {
        selector.advanceAlternative(nodes, walker, Walk::Modulator, walker.target);
    }

    if (restarted) {
        return Change::Restarted;
    }

    if (advances) {
        return Change::Advanced;
    }

    return Change::None;
}

std::optional<NodeInfo::Id> ModulatorWalk::findActiveModulatorRoot(const GraphSnapshot::NodeMap& nodes, const ChildSelector& selector,
                                                                   NodeInfo::Id regularNodeId) const noexcept [[clang::nonblocking]]
{
    const GraphSnapshot::Node* const hostNode = nodes.find(regularNodeId);

    if (hostNode == nullptr) {
        return std::nullopt;
    }

    const GraphSnapshot::Node& host = *hostNode;

    const int hostCount   = selector.nodeState.get(NodeStateSlot::Count, regularNodeId) + 1;
    const int randomValue = static_cast<int>(selector.selectionRandom >> 1);

    const GraphSnapshot::Node* chosenRoot = nullptr;

    WeightedPick weightedPick;

    for (const GraphSnapshot::Connection& connection : host.connections) {
        const GraphSnapshot::Node* const modRoot = eligibleModulatorRoot(nodes, selector.traversalKey, connection, hostCount);

        if (modRoot == nullptr) {
            continue;
        }

        weightedPick.tally(modRoot->countLimit, modRoot->probability);
    }

    if (! weightedPick.draw(randomValue)) {
        return std::nullopt;
    }

    for (const GraphSnapshot::Connection& connection : host.connections) {
        const GraphSnapshot::Node* const modRoot = eligibleModulatorRoot(nodes, selector.traversalKey, connection, hostCount);

        if (modRoot == nullptr) {
            continue;
        }

        if (weightedPick.accepts(modRoot->countLimit, modRoot->probability)) {
            chosenRoot = modRoot;

            break;
        }
    }

    if (chosenRoot == nullptr) {
        return std::nullopt;
    }

    const GraphSnapshot::Connection* const modRootConnection = host.findConnection(chosenRoot->nodeID);

    const bool alreadyWalking = gate.activeRootId == chosenRoot->nodeID && gate.hostId == regularNodeId;

    if (modRootConnection != nullptr && ! modRootConnection->isSynced && alreadyWalking) {
        return std::nullopt;
    }

    return chosenRoot->nodeID;
}

bool ModulatorWalk::isActive() const noexcept [[clang::nonblocking]]
{
    return gate.activeRootId.has_value();
}

bool ModulatorWalk::step()
{
    const bool restarted = decidedRestart;

    if (! decidedTarget.has_value()) {
        return false;
    }

    walker.last            = walker.target;
    walker.alternativeLast = walker.alternativeTarget;
    walker.target          = decidedTarget;

    decidedTarget.reset();

    decidedRestart = false;

    return restarted;
}

bool ModulatorWalk::tickRepeat(int repeatLimit)
{
    gate.repeatCount++;

    if (gate.repeatCount >= repeatLimit) {
        gate.repeatCount = 0;

        return true;
    }

    return false;
}

const GraphSnapshot::Node* ModulatorWalk::eligibleModulatorRoot(const GraphSnapshot::NodeMap& nodes, const TraversalInfo::Key& traversalKey, const GraphSnapshot::Connection& connection,
                                                   int hostCount) const
{
    const GraphSnapshot::Node* const childNode = nodes.find(connection.childId);

    const std::vector<TraversalInfo::Key>& disabled = connection.disabledTraversals;

    if (childNode == nullptr) {
        return nullptr;
    }

    if (childNode->nodeType != NodeInfo::Kind::ModulatorRoot) {
        return nullptr;
    }

    if (std::ranges::find(disabled, traversalKey) != disabled.end()) {
        return nullptr;
    }

    if (childNode->countLimit <= 0) {
        return nullptr;
    }

    if (hostCount % childNode->countLimit != 0) {
        return nullptr;
    }

    return childNode;
}

bool ModulatorWalk::isDescendantOf(const GraphSnapshot::NodeMap& nodes, NodeInfo::Id nodeId, std::optional<NodeInfo::Id> ancestorId)
{
    std::optional<NodeInfo::Id> current = nodeId;

    int guard = 0;

    if (! ancestorId.has_value() || nodeId == *ancestorId) {
        return false;
    }

    while (current.has_value() && guard++ < maximumAncestorSteps) {
        const GraphSnapshot::Node* const currentNode = nodes.find(current);

        if (currentNode == nullptr) {
            return false;
        }

        const std::optional<NodeInfo::Id> parent = currentNode->parentId;

        if (parent == ancestorId) {
            return true;
        }

        current = parent;
    }

    return false;
}
