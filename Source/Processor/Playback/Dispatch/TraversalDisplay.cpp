module;

#include "Libraries/JuceMacros.h"

module SequenceTree.Processor;

import SequenceTree.Core;
import SequenceTree.Libraries;
import std;

TraversalDisplay::TraversalDisplay(AudioUIBridge& b)
    : bridge(b)
{
}

void TraversalDisplay::showStep(const TraversalLogic::StepResult& step, const GraphSnapshot::NodeMap& nodes, int runId, int typeId) noexcept [[clang::nonblocking]]
{
    auto highlight = [&](std::optional<NodeInfo::Id> nodeId, BridgeCommands::HighlightKind kind) {
        const GraphSnapshot::Node* highlightedNode = nodes.find(nodeId);

        jassert(highlightedNode != nullptr || kind == BridgeCommands::HighlightKind::Hide);

        if (highlightedNode != nullptr) {
            bridge.highlightNode(*highlightedNode, kind, runId, typeId);
        }
    };

    if (step.leftAlternativeId.has_value()) {
        highlight(step.leftAlternativeId, BridgeCommands::HighlightKind::Hide);
    } else if (step.leftId.has_value()) {
        highlight(step.leftId, BridgeCommands::HighlightKind::Hide);
    }

    if (step.enteredAlternativeId.has_value()) {
        highlight(step.enteredAlternativeId, BridgeCommands::HighlightKind::Show);
    } else if (step.enteredId.has_value()) {
        highlight(step.enteredId, BridgeCommands::HighlightKind::Show);
    }

    if (step.referenceOffId.has_value()) {
        highlight(step.referenceOffId, BridgeCommands::HighlightKind::Hide);
    }

    if (step.clearTrail) {
        bridge.pushArrowReset(BridgeCommands::primaryTrail(runId));
    }

    if (step.pushCounts && step.countSourceNodeId.has_value()) {
        const GraphSnapshot::Node* countSourceNode = nodes.find(step.countSourceNodeId);

        bridge.pushCount(*step.countSourceNodeId, 0, 1);

        if (countSourceNode != nullptr) {
            for (const GraphSnapshot::Connection& connection : countSourceNode->connections) {
                const NodeInfo::Id childId = connection.childId;

                const GraphSnapshot::Node* childNode = nodes.find(childId);

                if (childNode == nullptr) {
                    continue;
                }

                int limit = childNode->countLimit;

                if (limit <= 0) {
                    continue;
                }

                int fill = step.countSourceCount % limit;

                if (fill == 0) {
                    fill = limit;
                }

                bridge.pushCount(childId, fill, limit);
            }
        }
    }
}

void TraversalDisplay::showModulatorStep(const Walker& shownWalker, ModulatorWalk::Change change, const ModulatorWalk& mod, const GraphSnapshot::NodeMap& nodes,
                                         int runId, int typeId) noexcept [[clang::nonblocking]]
{
    switch (change) {
        case ModulatorWalk::Change::Started:
            if (shownWalker.target.has_value()) {
                hideModulator(shownWalker, runId, typeId);
            }

            bridge.pushArrowReset(BridgeCommands::modulatorTrail(runId));
            break;

        case ModulatorWalk::Change::Stopped:
            hideModulator(shownWalker, runId, typeId);

            bridge.pushArrowReset(BridgeCommands::modulatorTrail(runId));
            break;

        case ModulatorWalk::Change::Restarted:
            bridge.pushArrowReset(BridgeCommands::modulatorTrail(runId));
            break;

        case ModulatorWalk::Change::None:
        case ModulatorWalk::Change::Advanced:
            break;
    }

    if (!mod.isActive() || ! mod.walker.target.has_value()) {
        return;
    }

    const GraphSnapshot::Node* const modulatorNode = nodes.find(mod.walker.target);

    std::optional<NodeInfo::Id> displayedId     = mod.walker.target;
    std::optional<NodeInfo::Id> lastDisplayedId = mod.walker.last;

    if (mod.walker.alternativeTarget.has_value()) {
        displayedId = mod.walker.alternativeTarget;
    }

    if (modulatorNode != nullptr) {
        const GraphSnapshot::Node* displayedNode = nodes.find(displayedId);

        if (displayedNode != nullptr) {
            bridge.highlightNode(*displayedNode, BridgeCommands::HighlightKind::Show, runId, typeId);
        }
    }

    if (mod.walker.alternativeLast.has_value()) {
        lastDisplayedId = mod.walker.alternativeLast;
    }

    if (lastDisplayedId.has_value() && lastDisplayedId != displayedId) {
        const GraphSnapshot::Node* lastNode = nodes.find(lastDisplayedId);

        if (lastNode != nullptr) {
            bridge.highlightNode(*lastNode, BridgeCommands::HighlightKind::Hide, runId, typeId);
        }
    }
}

void TraversalDisplay::showNoteProgress(const NoteDispatch& dispatch, const NotePlan& plan, const GraphSnapshot::NodeMap& nodes) noexcept [[clang::nonblocking]]
{
    if (plan.alternativeNode != nullptr) {
        const GraphSnapshot::Node* alternativeNodeParent = nodes.find(plan.alternativeNode->parentId);

        if (alternativeNodeParent != nullptr) {
            showPrimaryArrow(dispatch, *plan.alternativeNode, nullptr, alternativeNodeParent, plan.alternativeDanglingIndex);
        }
    }

    showPrimaryArrow(dispatch, dispatch.node, plan.alternativeNode, plan.nextTarget, plan.danglingIndex);

    showModulatorArrow(dispatch, plan.modulatorNode, plan.nextModulatorTarget, plan.modulatorDanglingIndex);

    if (plan.alternativeModulatorNode != nullptr) {
        const GraphSnapshot::Node* alternativeModulatorHost = nodes.find(plan.alternativeModulatorNode->parentId);

        if (alternativeModulatorHost != nullptr) {
            showModulatorArrow(dispatch, plan.alternativeModulatorNode, alternativeModulatorHost, plan.modulatorDanglingIndex);
        }
    }
}

void TraversalDisplay::hideModulator(const Walker& walker, int runId, int typeId) noexcept [[clang::nonblocking]]
{
    std::optional<NodeInfo::Id> displayedId = walker.target;

    if (walker.alternativeTarget.has_value()) {
        displayedId = walker.alternativeTarget;
    }

    if (displayedId.has_value()) {
        bridge.highlightNode(*displayedId, BridgeCommands::HighlightKind::Hide, runId, typeId);
    }
}

void TraversalDisplay::clearWalk(const TraversalLogic& traversal, NodeInfo::Id shownNodeId, int runId) noexcept [[clang::nonblocking]]
{
    const int removedTypeId = traversal.traversal.key.typeId;

    bridge.highlightNode(shownNodeId, BridgeCommands::HighlightKind::Hide, runId, removedTypeId);

    if (traversal.primary.alternativeTarget.has_value()) {
        bridge.highlightNode(*traversal.primary.alternativeTarget, BridgeCommands::HighlightKind::Hide, runId, removedTypeId);
    }

    if (traversal.mod.isActive()) {
        hideModulator(traversal.mod.walker, runId, removedTypeId);
    }

    bridge.pushArrowReset(BridgeCommands::primaryTrail(runId));
    bridge.pushArrowReset(BridgeCommands::modulatorTrail(runId));
}

void TraversalDisplay::showPrimaryArrow(const NoteDispatch& dispatch, const GraphSnapshot::Node& arrowNode, const GraphSnapshot::Node* voicedAlternative,
                                        const GraphSnapshot::Node* nextTarget, std::optional<std::size_t> danglingIndex) noexcept [[clang::nonblocking]]
{
    NodeInfo::Id sourceId = arrowNode.nodeID;

    BridgeCommands::ArrowTarget target;

    if (nextTarget == nullptr && ! danglingIndex.has_value()) {
        return;
    }

    if (voicedAlternative != nullptr && nextTarget != nullptr) {
        const GraphSnapshot::Connection* const alternativeJump = voicedAlternative->findConnection(nextTarget->nodeID);

        if (alternativeJump != nullptr && alternativeJump->isTreeJump) {
            sourceId = voicedAlternative->nodeID;
        }
    }

    if (nextTarget != nullptr) {
        target = nextTarget->nodeID;
    }
    else {
        target = BridgeCommands::DanglingArrow { *danglingIndex };
    }

    bridge.send(BridgeCommands::ArrowCommand { .parentNodeId = sourceId, .target = target, .durationMs = dispatch.wallClockMs,
                                               .trailId = BridgeCommands::primaryTrail(dispatch.runId), .traversalId = dispatch.typeId,
                                               .source = dispatch.source });
}

void TraversalDisplay::showModulatorArrow(const NoteDispatch& dispatch, const GraphSnapshot::Node* modulatorNode, const GraphSnapshot::Node* nextModulatorTarget,
                                          std::optional<std::size_t> danglingIndex)
{
    BridgeCommands::ArrowTarget target;

    if (modulatorNode == nullptr) {
        return;
    }

    if (nextModulatorTarget == nullptr && ! danglingIndex.has_value()) {
        bridge.pushArrowReset(BridgeCommands::modulatorTrail(dispatch.runId));

        return;
    }

    if (nextModulatorTarget != nullptr) {
        target = nextModulatorTarget->nodeID;
    }
    else {
        target = BridgeCommands::DanglingArrow { *danglingIndex };
    }

    bridge.send(BridgeCommands::ArrowCommand { .parentNodeId = modulatorNode->nodeID, .target = target, .durationMs = dispatch.wallClockMs,
                                               .trailId = BridgeCommands::modulatorTrail(dispatch.runId), .traversalId = dispatch.typeId,
                                               .source = dispatch.source });
}
