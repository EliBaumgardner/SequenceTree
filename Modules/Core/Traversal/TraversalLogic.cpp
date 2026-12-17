module;

#include "lua.h"

#include <algorithm>
#include <cstddef>
#include <memory>
#include <optional>
#include <ranges>
#include <span>
#include <vector>

module SequenceTree.Core;

void TraversalLogic::reset(int root, const TraversalInfo::Settings& newTraversal) noexcept [[clang::nonblocking]]
{
    childSelector.nodeState.clear();

    primary = {};

    traversal                  = newTraversal;
    childSelector.traversalKey = newTraversal.key;

    mod  = {};
    loop = {};

    rootId              = root;
    referenceTargetId   = -1;
    pendingJumpTargetId = -1;

    membersGeneration   = 0;
    state               = TraversalState::End;

    childSelector.selectionRandom = (static_cast<unsigned int>(root) * seedRootMultiplier
                                     ^ static_cast<unsigned int>(newTraversal.key.typeId) * seedTypeMultiplier
                                     ^ static_cast<unsigned int>(newTraversal.key.instance) * seedInstanceMultiplier
                                     ^ seedOffset) | 1u;
}

void TraversalLogic::begin(const GraphSnapshot::NodeMap& nodes, int startNodeId, int graphLoopLimit) noexcept [[clang::nonblocking]]
{
    primary.target = startNodeId;
    state = TraversalState::Active;

    loop.active   = true;
    loop.count    = 0;
    loop.limit    = graphLoopLimit;
    loop.returnId = -1;

    if (mode == TraversalMode::Preview) {
        loop.limit = 1;

        seedPreviewCounts(nodes);
    }

    childSelector.advanceAlternative(nodes, primary, Walk::Primary, startNodeId);
}

void TraversalLogic::beginPreview(const GraphSnapshot::NodeMap& nodes, int startNodeId, int alternativeId) noexcept [[clang::nonblocking]]
{
    begin(nodes, startNodeId, 1);

    loop.returnId = startNodeId;

    if (alternativeId == -1) {
        return;
    }

    childSelector.nodeState.set(NodeStateSlot::ActiveAlternative, startNodeId, alternativeId);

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
    const int targetId = primary.target;

    int chosenNodeId = -1;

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
        childSelector.nodeState.increment(NodeStateSlot::Count, targetId);

        state = deadEndState;

        return;
    }

    const int jumpTargetId = childSelector.selectTreeJumpChild(nodes, primary, *targetNode);

    if (jumpTargetId != -1) {
        childSelector.nodeState.increment(NodeStateSlot::Count, targetId);
        childSelector.nodeState.set(NodeStateSlot::SwitchCandidate, targetId, -1);

        pendingJumpTargetId = jumpTargetId;
        state               = TraversalState::Jump;

        return;
    }

    chosenNodeId = childSelector.chooseChild(nodes, primary, NodeStateSlot::Count, &ChildSelector::isAdvanceableChild);

    if (chosenNodeId  != -1) {
        const GraphSnapshot::Node* const nextTargetNode = nodes.find(chosenNodeId);

        if (nextTargetNode == nullptr) {
            primary.alternativeTarget = -1;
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

void TraversalLogic::advanceCrossTreeCounts(const GraphSnapshot::NodeMap& nodes, BoundedList<int>& traverserIds) noexcept [[clang::nonblocking]]
{
    auto scanHost = [&](int hostId) noexcept [[clang::nonblocking]] {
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

            const int childId = connection.childId;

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

    if (primary.alternativeTarget != -1) {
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
    const int count = childSelector.nodeState.get(NodeStateSlot::Count, primary.target) + 1;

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

    if (targetNode != nullptr) {
        const int jumpTargetId = childSelector.selectTreeJumpChild(nodes, primary, *targetNode);

        if (jumpTargetId != -1) {
            const GraphSnapshot::Node* const jumpTargetNode = nodes.find(jumpTargetId);

            if (jumpTargetNode != nullptr) {
                return jumpTargetNode;
            }
        }
    }

    const GraphSnapshot::Node* const switchCandidate = nodes.find(childSelector.nodeState.get(NodeStateSlot::SwitchCandidate, primary.target));

    if (switchCandidate != nullptr && switchCandidate->nodeID != primary.target) {
        const int switchCountLimit = switchCandidate->switchCountLimit;
        const int switchCount      = childSelector.nodeState.get(NodeStateSlot::SwitchCount, primary.target) + 1;

        if (switchCount < switchCountLimit && switchCountLimit > 1) {
            return switchCandidate;
        }
    }

    const int peekTargetId = childSelector.selectNextChild(nodes, primary.target, count, &ChildSelector::isAudibleChild);

    if (peekTargetId == -1 || peekTargetId == primary.target) {
        return nullptr;
    }

    const GraphSnapshot::Node* const peekNode = nodes.find(peekTargetId);

    if (peekNode == nullptr) {
        return nullptr;
    }

    const GraphSnapshot::Node* const entryNode = ChildSelector::subLoopEntryFor(nodes, primary, primary.target, peekTargetId);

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

    const bool needsDecision = mod.decidedTarget == -1 && mod.isActive() && mod.walker.target != -1
                            && nodes.find(mod.walker.target) != nullptr;

    std::optional<int> scriptChoice;

    if (needsDecision && scriptAdvances) {
        ScriptRun run(makeScriptContext(nodes, Walk::Modulator, ScriptWrites::Commit, reportHost));

        const int scriptArguments[] = { 1 };

        scriptChoice = run.call(script->advanceRef, scriptArguments);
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

TraversalLogic::StepResult TraversalLogic::stepActive(const GraphSnapshot::NodeMap& nodes, int steps)
{
    StepResult result;

    advance(nodes, steps);

    childSelector.selectionRandom ^= childSelector.selectionRandom << xorshiftFirstShift;
    childSelector.selectionRandom ^= childSelector.selectionRandom >> xorshiftSecondShift;
    childSelector.selectionRandom ^= childSelector.selectionRandom << xorshiftThirdShift;

    const int leftId            = primary.last;
    const int leftAlternativeId = primary.alternativeLast;

    result.pushCounts        = mode == TraversalMode::Live;
    result.countSourceNodeId = leftId;
    result.countSourceCount  = childSelector.nodeState.get(NodeStateSlot::Count, leftId);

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
    const GraphSnapshot::Node* const returnNode = nodes.find(loop.returnId);

    loop.count++;

    if (loop.limit > 0 && loop.count >= loop.limit) {
        state                    = TraversalState::End;

        result.kind              = StepResult::Kind::Ended;
        result.leftId            = primary.target;
        result.leftAlternativeId = primary.alternativeTarget;
        result.clearTrail        = true;

        return;
    }

    result.kind              = StepResult::Kind::LoopedToRoot;
    result.leftId            = primary.target;
    result.leftAlternativeId = primary.alternativeTarget;

    primary.target = rootId;

    if (returnNode != nullptr) {
        rootId         = returnNode->graphID;
        primary.target = returnNode->nodeID;
    }

    if (primary.subRootNode != -1) {
        const int subRootTarget = childSelector.advanceSubRoot(nodes, primary);

        if (subRootTarget != -1) {
            primary.target = subRootTarget;
        }
    }

    childSelector.advanceAlternative(nodes, primary, Walk::Primary, primary.target);

    result.enteredId            = primary.target;
    result.enteredAlternativeId = primary.alternativeTarget;
    result.clearTrail = true;

    const GraphSnapshot::Node* const enteredNode = nodes.find(primary.target);

    if (enteredNode != nullptr && enteredNode->encapsulationEntryId == primary.target) {
        childSelector.armSubLoop(primary, *enteredNode, mode);
    }

    state = TraversalState::Active;
}

void TraversalLogic::handleTreeJump(const GraphSnapshot::NodeMap& nodes, StepResult& result)
{
    const int jumpTargetId = pendingJumpTargetId;

    pendingJumpTargetId    = -1;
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

    primary.target            = rootId;
    primary.subRootNode       = -1;
    primary.alternativeTarget = -1;
    primary.alternativeLast   = -1;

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

void TraversalLogic::advanceByScript(const GraphSnapshot::NodeMap& nodes, const GraphSnapshot::Node& leavingNode, int steps,
                                     TraversalState deadEndState)
{
    const int scriptArguments[] = { std::min(steps, maxAdvanceSteps) };

    ScriptRun run(makeScriptContext(nodes, Walk::Primary, ScriptWrites::Commit, reportHost));

    const int chosenId = run.call(script->advanceRef, scriptArguments);

    const GraphSnapshot::Node*       const chosenNode = nodes.find(chosenId);
    const GraphSnapshot::Connection* const connection = leavingNode.findConnection(chosenId);

    if (chosenNode == nullptr || chosenId == leavingNode.nodeID) {
        state = deadEndState;

        return;
    }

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

        if (node.alternativeRootId != -1 && seededCount > 0 && ChildSelector::isModulatorChild(node.nodeType)) {
            childSelector.nodeState.set(NodeStateSlot::ActiveAlternative, node.nodeID, NodeStateTable::hostPlays);
        }
    }
}

void TraversalLogic::seedAlternativeChoices(const GraphSnapshot::NodeMap& nodes) noexcept [[clang::nonblocking]]
{
    const int seededCount = previewVisitCount - 1;

    const auto seedableNodes = nodes.sortedById | std::views::take(NodeRowSlab::previewRowCapacity);

    for (const auto& seedableHost : seedableNodes) {
        const GraphSnapshot::Node& host = *seedableHost;

        if (host.alternativeRootId == -1 || ! ChildSelector::isAudibleChild(host.nodeType)) {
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
