module SequenceTree.Core;

import "Libraries/Scripting.h";
import std;

void TraversalLogic::reset(NodeInfo::Id root, const TraversalInfo::Settings& newTraversal) noexcept [[clang::nonblocking]]
{
    const auto rootSeed = static_cast<unsigned int>(std::to_underlying(root));

    childSelector.nodeState.clear();

    primary = {};

    traversal                  = newTraversal;
    childSelector.traversalKey = newTraversal.key;

    mod  = {};
    loop = {};

    rootId = root;

    referenceTargetId.reset();
    pendingJumpTargetId.reset();

    membersGeneration   = 0;
    state               = TraversalState::End;

    childSelector.selectionRandom = (rootSeed * seedRootMultiplier
                                     ^ static_cast<unsigned int>(newTraversal.key.typeId) * seedTypeMultiplier
                                     ^ static_cast<unsigned int>(newTraversal.key.instance) * seedInstanceMultiplier
                                     ^ seedOffset) | 1u;
}

void TraversalLogic::begin(const GraphSnapshot::NodeMap& nodes, NodeInfo::Id startNodeId, int graphLoopLimit) noexcept [[clang::nonblocking]]
{
    primary.target = startNodeId;
    state = TraversalState::Active;

    loop.active = true;
    loop.count  = 0;
    loop.limit  = graphLoopLimit;

    loop.returnId.reset();

    if (mode == TraversalMode::Preview) {
        loop.limit = 1;

        seedPreviewCounts(nodes);
    }

    childSelector.advanceAlternative(nodes, primary, Walk::Primary, startNodeId);
}

void TraversalLogic::beginPreview(const GraphSnapshot::NodeMap& nodes, NodeInfo::Id startNodeId, std::optional<NodeInfo::Id> alternativeId) noexcept [[clang::nonblocking]]
{
    begin(nodes, startNodeId, 1);

    loop.returnId = startNodeId;

    if (! alternativeId.has_value()) {
        return;
    }

    childSelector.nodeState.setVoice(startNodeId, *alternativeId);

    primary.alternativeTarget = alternativeId;
}

void TraversalLogic::restoreFrom(const TraversalLogic& source) noexcept [[clang::nonblocking]]
{
    traversal = source.traversal;
    primary   = source.primary;
    loop      = source.loop;
    mod       = source.mod;
    rootId    = source.rootId;
    state     = source.state;

    referenceTargetId   = source.referenceTargetId;
    pendingJumpTargetId = source.pendingJumpTargetId;
    membersGeneration   = source.membersGeneration;

    childSelector.traversalKey    = source.childSelector.traversalKey;
    childSelector.selectionRandom = source.childSelector.selectionRandom;

    childSelector.nodeState.restoreFrom(source.childSelector.nodeState);
}

void TraversalLogic::advance(const GraphSnapshot::NodeMap& nodes, int steps)
{
    const std::optional<NodeInfo::Id> targetId = primary.target;

    std::optional<NodeInfo::Id> chosenNodeId;

    TraversalState deadEndState = TraversalState::End;

    referenceTargetId       = primary.last;
    primary.last            = targetId;
    primary.alternativeLast = primary.alternativeTarget;

    if (loop.active) {
        deadEndState = TraversalState::Reset;
    }

    const GraphSnapshot::Node* const targetNode = nodes.find(targetId);

    if (targetNode == nullptr) {
        state = deadEndState;

        return;
    }

    if (script != nullptr && script->advanceRef != LUA_NOREF) {
        advanceByScript(nodes, *targetNode, steps, deadEndState);

        return;
    }

    if (targetNode->connections.empty()) {
        childSelector.nodeState.increment(NodeStateSlot::Count, targetNode->nodeID);

        state = deadEndState;

        return;
    }

    const std::optional<NodeInfo::Id> jumpTargetId = childSelector.selectTreeJumpChild(nodes, primary, *targetNode);

    if (jumpTargetId.has_value()) {
        childSelector.nodeState.increment(NodeStateSlot::Count, targetNode->nodeID);
        childSelector.nodeState.setChoice(NodeChoiceSlot::SwitchCandidate, targetNode->nodeID, std::nullopt);

        pendingJumpTargetId = jumpTargetId;
        state               = TraversalState::Jump;

        return;
    }

    chosenNodeId = childSelector.chooseChild(nodes, primary, NodeStateSlot::Count, &ChildSelector::isAdvanceableChild);

    if (chosenNodeId.has_value()) {
        const GraphSnapshot::Node* const nextTargetNode = nodes.find(chosenNodeId);

        if (nextTargetNode == nullptr) {
            primary.alternativeTarget.reset();
        }
        else {
            primary.target = chosenNodeId;

            childSelector.advanceAlternative(nodes, primary, Walk::Primary, chosenNodeId);

            childSelector.armSubLoop(primary, *nextTargetNode, mode);
        }
    }

    if (primary.target == primary.last) {
        state = deadEndState;

        return;
    }

    skipAhead(nodes, steps);
}

void TraversalLogic::advanceCrossTreeCounts(const GraphSnapshot::NodeMap& nodes, BoundedList<NodeInfo::Id>& traverserIds) noexcept [[clang::nonblocking]]
{
    auto scanHost = [&](std::optional<NodeInfo::Id> hostId) noexcept [[clang::nonblocking]] {
        const GraphSnapshot::Node* const hostNode = nodes.find(hostId);

        if (hostNode == nullptr) {
            return;
        }

        for (const GraphSnapshot::Connection& connection : hostNode->connections) {
            if (static_cast<int>(traverserIds.size()) >= maxCrossTreeTargets || traverserIds.size() >= traverserIds.capacity()) {
                return;
            }

            if (!connection.isCrossRoot) {
                continue;
            }

            const std::vector<TraversalInfo::Key>& disabled = connection.disabledTraversals;

            if (std::ranges::find(disabled, traversal.key) != disabled.end()) {
                continue;
            }

            const NodeInfo::Id childId = connection.childId;

            const GraphSnapshot::Node* const childEntry = nodes.find(childId);

            if (childEntry == nullptr) {
                continue;
            }

            const GraphSnapshot::Node& childNode = *childEntry;

            if (childNode.nodeType != NodeInfo::Kind::Root) {
                continue;
            }

            if (childNode.nodeID == rootId) {
                continue;
            }

            if (childNode.countLimit <= 0) {
                continue;
            }

            int& count       = childSelector.nodeState.ref(NodeStateSlot::CrossTree      , childId);
            int& switchCount = childSelector.nodeState.ref(NodeStateSlot::CrossTreeSwitch, childId);

            if (switchCount > 0) {
                traverserIds.push(childId);

                switchCount++;

                if (switchCount >= childNode.switchCountLimit) {
                    switchCount = 0;
                    count       = 0;
                }
            }
            else {
                count++;

                if (count >= childNode.countLimit) {
                    traverserIds.push(childId);

                    if (childNode.switchCountLimit > 1) {
                        switchCount = 1;
                    }
                    else {
                        count = 0;
                    }
                }
            }
        }
    };

    traverserIds.clear();

    scanHost(primary.target);

    if (primary.alternativeTarget.has_value()) {
        scanHost(primary.alternativeTarget);
    }
}

TraversalLogic::StepResult TraversalLogic::handleNodeEvent(const GraphSnapshot::NodeMap& nodes, int steps) noexcept [[clang::nonblocking]] {
    switch (state) {
        case TraversalState::Active:
            return stepActive(nodes, steps);

        case TraversalState::End: {
            StepResult result;
            fillEndedResult(result);
            return result;
        }

        case TraversalState::Reset:
        case TraversalState::Jump:
            return {};
    }

    return {};
}

ScriptRunContext TraversalLogic::makeScriptContext(const GraphSnapshot::NodeMap& nodes, Walk walk, ScriptWrites writes,
                                                   ScriptHost* host) noexcept [[clang::nonblocking]]
{
    const int randomValue = static_cast<int>(childSelector.selectionRandom >> 1);

    int sharedSlot = -1;

    if (sharedGlobals != nullptr) {
        sharedSlot = sharedGlobals->slot;
    }

    ScriptRunContext context { *script, nodes, childSelector.nodeState, traversal.key, randomValue, primary.target, NodeStateSlot::Count,
                               &ChildSelector::isAdvanceableChild, writes, host, scriptSlot, sharedSlot, scriptSafepoints };

    if (walk == Walk::Modulator) {
        context.currentNodeId = mod.walker.target;
        context.countSlot     = NodeStateSlot::ModulatorCount;
        context.isEligible    = &ChildSelector::isModulatorChild;
    }

    ScriptRunContext initialContext = context;

    initialContext.writes = ScriptWrites::Commit;
    initialContext.host   = reportHost;

    if (sharedGlobals != nullptr && sharedGlobals->generation != script->generation) {
        sharedGlobals->generation = script->generation;

        ScriptRun(initialContext).start(ScriptTable::Shared);
    }

    if (membersGeneration != script->generation) {
        membersGeneration = script->generation;

        ScriptRun(initialContext).start(ScriptTable::Traversal);
    }

    return context;
}

const GraphSnapshot::Node* TraversalLogic::peekNextTarget(const GraphSnapshot::NodeMap& nodes) noexcept [[clang::nonblocking]]
{
    const GraphSnapshot::Node* const targetNode = nodes.find(primary.target);

    if (script != nullptr && script->advanceRef != LUA_NOREF) {
        ScriptRun run(makeScriptContext(nodes, Walk::Primary, ScriptWrites::Trial, nullptr));

        const int scriptArguments[] = { 1 };

        const GraphSnapshot::Node* const scriptTarget = nodes.find(run.call(script->advanceRef, scriptArguments));

        if (scriptTarget == nullptr || scriptTarget->nodeID == primary.target) {
            return nullptr;
        }

        return scriptTarget;
    }

    if (targetNode == nullptr) {
        return nullptr;
    }

    const NodeInfo::Id targetId = targetNode->nodeID;

    const int count = childSelector.nodeState.get(NodeStateSlot::Count, targetId) + 1;

    const std::optional<NodeInfo::Id> jumpTargetId = childSelector.selectTreeJumpChild(nodes, primary, *targetNode);

    const GraphSnapshot::Node* const jumpTargetNode = nodes.find(jumpTargetId);

    if (jumpTargetNode != nullptr) {
        return jumpTargetNode;
    }

    const GraphSnapshot::Node* const switchCandidate = nodes.find(childSelector.nodeState.getChoice(NodeChoiceSlot::SwitchCandidate, targetId));

    if (switchCandidate != nullptr && switchCandidate->nodeID != targetId) {
        const int switchCountLimit = switchCandidate->switchCountLimit;
        const int switchCount      = childSelector.nodeState.get(NodeStateSlot::SwitchCount, targetId) + 1;

        if (switchCount < switchCountLimit && switchCountLimit > 1) {
            return switchCandidate;
        }
    }

    const std::optional<NodeInfo::Id> peekTargetId = childSelector.selectNextChild(nodes, targetId, count, &ChildSelector::isAudibleChild);

    if (! peekTargetId.has_value() || *peekTargetId == targetId) {
        return nullptr;
    }

    const GraphSnapshot::Node* const peekNode = nodes.find(peekTargetId);

    if (peekNode == nullptr) {
        return nullptr;
    }

    const GraphSnapshot::Node* const entryNode = ChildSelector::subLoopEntryFor(nodes, primary, targetId, peekTargetId);

    if (entryNode == nullptr) {
        return peekNode;
    }

    const int subLoopCount = childSelector.nodeState.get(NodeStateSlot::SubRootCount, entryNode->nodeID) + 1;

    if (entryNode->subLoopCountLimit > 0 && subLoopCount >= entryNode->subLoopCountLimit) {
        return peekNode;
    }

    return entryNode;
}

const GraphSnapshot::Node* TraversalLogic::decideNextModulator(const GraphSnapshot::NodeMap& nodes) noexcept [[clang::nonblocking]]
{
    const bool scriptAdvances = script != nullptr && script->advanceRef != LUA_NOREF;

    const bool needsDecision = ! mod.decidedTarget.has_value() && mod.isActive() && nodes.find(mod.walker.target) != nullptr;

    std::optional<ModulatorWalk::ScriptChoice> scriptChoice;

    if (needsDecision && scriptAdvances) {
        ScriptRun run(makeScriptContext(nodes, Walk::Modulator, ScriptWrites::Commit, reportHost));

        const int scriptArguments[] = { 1 };

        scriptChoice = ModulatorWalk::ScriptChoice { run.call(script->advanceRef, scriptArguments) };
    }

    if (needsDecision) {
        mod.decide(nodes, childSelector, mode, scriptChoice);
    }

    if (mod.decidedRestart) {
        return nullptr;
    }

    return nodes.find(mod.decidedTarget);
}

bool TraversalLogic::shouldTraverse() const noexcept [[clang::nonblocking]]
{
    return state != TraversalState::End;
}

TraversalLogic::StepResult TraversalLogic::stepActive(const GraphSnapshot::NodeMap& nodes, int steps) noexcept [[clang::nonblocking]]
{
    StepResult result;

    advance(nodes, steps);

    childSelector.selectionRandom ^= childSelector.selectionRandom << xorshiftFirstShift;
    childSelector.selectionRandom ^= childSelector.selectionRandom >> xorshiftSecondShift;
    childSelector.selectionRandom ^= childSelector.selectionRandom << xorshiftThirdShift;

    const std::optional<NodeInfo::Id> leftId            = primary.last;
    const std::optional<NodeInfo::Id> leftAlternativeId = primary.alternativeLast;

    result.pushCounts        = mode == TraversalMode::Live;
    result.countSourceNodeId = leftId;

    if (leftId.has_value()) {
        result.countSourceCount = childSelector.nodeState.get(NodeStateSlot::Count, *leftId);
    }

    switch (state) {
        case TraversalState::Active:
            result.kind                 = StepResult::Kind::Advanced;
            result.leftId               = leftId;
            result.leftAlternativeId    = leftAlternativeId;
            result.enteredId            = primary.target;
            result.enteredAlternativeId = primary.alternativeTarget;
            break;

        case TraversalState::Reset:
            handleLoopReset(nodes, result);
            break;

        case TraversalState::Jump:
            handleTreeJump(nodes, result);
            break;

        case TraversalState::End:
            fillEndedResult(result);
            break;
    }

    return result;
}

void TraversalLogic::handleLoopReset(const GraphSnapshot::NodeMap& nodes, StepResult& result)
{
    std::optional<NodeInfo::Id> restartId = childSelector.advanceSubRoot(nodes, primary);

    result.leftId            = primary.target;
    result.leftAlternativeId = primary.alternativeTarget;
    result.clearTrail        = true;

    if (! restartId.has_value() || *restartId == rootId) {
        restartId = finishPass(nodes);
    }

    if (! restartId.has_value()) {
        state       = TraversalState::End;
        result.kind = StepResult::Kind::Ended;

        return;
    }

    result.kind    = StepResult::Kind::LoopedToRoot;
    primary.target = restartId;

    childSelector.advanceAlternative(nodes, primary, Walk::Primary, primary.target);

    result.enteredId            = primary.target;
    result.enteredAlternativeId = primary.alternativeTarget;

    const GraphSnapshot::Node* const enteredNode = nodes.find(primary.target);

    if (enteredNode != nullptr && enteredNode->encapsulationEntryId == enteredNode->nodeID) {
        childSelector.armSubLoop(primary, *enteredNode, mode);
    }

    state = TraversalState::Active;
}

void TraversalLogic::handleTreeJump(const GraphSnapshot::NodeMap& nodes, StepResult& result)
{
    const std::optional<NodeInfo::Id> jumpTargetId = pendingJumpTargetId;

    pendingJumpTargetId.reset();

    state = TraversalState::Active;

    const GraphSnapshot::Node* const jumpTargetNode = nodes.find(jumpTargetId);

    if (jumpTargetNode == nullptr) {
        return;
    }

    result.kind              = StepResult::Kind::JumpedToTree;
    result.leftId            = primary.target;
    result.leftAlternativeId = primary.alternativeLast;
    result.jumpedFromRootId  = rootId;

    rootId = jumpTargetNode->nodeID;

    primary.target   = rootId;
    primary.subLoops = {};

    primary.alternativeTarget.reset();
    primary.alternativeLast.reset();

    childSelector.advanceAlternative(nodes, primary, Walk::Primary, rootId);

    result.enteredId            = rootId;
    result.enteredAlternativeId = primary.alternativeTarget;
    result.clearTrail           = true;

    loop.active = true;
    loop.count  = 0;

    if (mode == TraversalMode::Live) {
        loop.limit = 0;
    }
}

void TraversalLogic::fillEndedResult(StepResult& result) const
{
    result.kind              = StepResult::Kind::Ended;
    result.leftId            = primary.target;
    result.leftAlternativeId = primary.alternativeTarget;
    result.referenceOffId    = referenceTargetId;
    result.clearTrail        = true;
}

std::optional<NodeInfo::Id> TraversalLogic::finishPass(const GraphSnapshot::NodeMap& nodes) noexcept [[clang::nonblocking]]
{
    const GraphSnapshot::Node* const returnNode = nodes.find(loop.returnId);

    loop.count++;

    if (loop.limit > 0 && loop.count >= loop.limit) {
        return std::nullopt;
    }

    if (returnNode == nullptr) {
        return rootId;
    }

    rootId = returnNode->graphID;

    return returnNode->nodeID;
}

void TraversalLogic::advanceByScript(const GraphSnapshot::NodeMap& nodes, const GraphSnapshot::Node& leavingNode, int steps,
                                     TraversalState deadEndState)
{
    const int scriptArguments[] = { std::min(steps, maxAdvanceSteps) };

    ScriptRun run(makeScriptContext(nodes, Walk::Primary, ScriptWrites::Commit, reportHost));

    const GraphSnapshot::Node* const chosenNode = nodes.find(run.call(script->advanceRef, scriptArguments));

    if (chosenNode == nullptr || chosenNode->nodeID == leavingNode.nodeID) {
        state = deadEndState;

        return;
    }

    const NodeInfo::Id chosenId = chosenNode->nodeID;

    const GraphSnapshot::Connection* const connection = leavingNode.findConnection(chosenId);

    if (connection != nullptr && connection->isTreeJump) {
        pendingJumpTargetId = chosenId;
        state               = TraversalState::Jump;

        return;
    }

    primary.target = chosenId;

    childSelector.advanceAlternative(nodes, primary, Walk::Primary, chosenId);
}

void TraversalLogic::skipAhead(const GraphSnapshot::NodeMap& nodes, int steps)
{
    const int stepCount = std::min(steps, maxAdvanceSteps);

    for (int skipped = 1; skipped < stepCount; ++skipped) {
        const GraphSnapshot::Node* const skipTarget = peekNextTarget(nodes);

        if (skipTarget == nullptr || skipTarget->nodeType == NodeInfo::Kind::Root) {
            return;
        }

        primary.target = skipTarget->nodeID;

        childSelector.advanceAlternative(nodes, primary, Walk::Primary, primary.target);
    }
}

void TraversalLogic::seedPreviewCounts(const GraphSnapshot::NodeMap& nodes) noexcept [[clang::nonblocking]]
{
    if (previewVisitCount <= 1) {
        return;
    }

    seedVisitCounts(nodes);

    seedAlternativeChoices(nodes);
}

void TraversalLogic::seedVisitCounts(const GraphSnapshot::NodeMap& nodes) noexcept [[clang::nonblocking]]
{
    const int seededCount = previewVisitCount - 1;

    const auto seedableNodes = nodes.sortedById | std::views::take(NodeRowSlab::previewRowCapacity);

    for (const auto& seedable : seedableNodes) {
        const GraphSnapshot::Node& node = *seedable;

        childSelector.nodeState.set(NodeStateSlot::ModulatorCount, node.nodeID, seededCount);
        childSelector.nodeState.set(NodeStateSlot::Chord, node.nodeID, seededCount);

        if (node.nodeType != NodeInfo::Kind::Alternative) {
            childSelector.nodeState.set(NodeStateSlot::Count, node.nodeID, seededCount);
        }

        if (node.countLimit > 0) {
            const int seededCrossTreeCount = seededCount % node.countLimit;

            childSelector.nodeState.set(NodeStateSlot::CrossTree, node.nodeID, seededCrossTreeCount);
        }

        if (node.alternativeRootId.has_value() && seededCount > 0 && ChildSelector::isModulatorChild(node.nodeType)) {
            childSelector.nodeState.setVoice(node.nodeID, HostVoice {});
        }
    }
}

void TraversalLogic::seedAlternativeChoices(const GraphSnapshot::NodeMap& nodes) noexcept [[clang::nonblocking]]
{
    const int seededCount = previewVisitCount - 1;

    const auto seedableNodes = nodes.sortedById | std::views::take(NodeRowSlab::previewRowCapacity);

    for (const auto& seedableHost : seedableNodes) {
        const GraphSnapshot::Node& host = *seedableHost;

        if (! host.alternativeRootId.has_value() || ! ChildSelector::isAudibleChild(host.nodeType)) {
            continue;
        }

        for (int visit = 1; visit < previewVisitCount; ++visit) {
            const int countedVisits = visit - 1;

            childSelector.nodeState.set(NodeStateSlot::Count, host.nodeID, countedVisits);

            childSelector.advanceAlternative(nodes, primary, Walk::Primary, host.nodeID);
        }

        childSelector.nodeState.set(NodeStateSlot::Count, host.nodeID, seededCount);
    }
}
