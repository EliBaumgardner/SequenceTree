module SequenceTree.Processor;

import "Libraries/JuceProcessor.h";

TraversalDisplay::TraversalDisplay(BridgeWriter& writer)
    : writer(writer)
{
}

void TraversalDisplay::showStep(const TraversalLogic::StepResult& step, const GraphSnapshot::NodeMap& nodes, int runId, int typeId) noexcept [[clang::nonblocking]]
{
    auto highlight = [&](std::optional<NodeInfo::Id> nodeId, BridgeCommands::HighlightKind kind) {
        const GraphSnapshot::Node* highlightedNode = nodes.find(nodeId);

        jassert(highlightedNode != nullptr || kind == BridgeCommands::HighlightKind::Hide);

        if (highlightedNode != nullptr) {
            writer.highlightNode(*highlightedNode, kind, runId, typeId);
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
        writer.pushArrowReset(BridgeCommands::primaryTrail(runId));
    }

    if (step.pushCounts && step.countSourceNodeId.has_value()) {
        showCounts(*step.countSourceNodeId, step.countSourceCount, nodes);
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

            writer.pushArrowReset(BridgeCommands::modulatorTrail(runId));
            break;

        case ModulatorWalk::Change::Stopped:
            hideModulator(shownWalker, runId, typeId);

            writer.pushArrowReset(BridgeCommands::modulatorTrail(runId));
            break;

        case ModulatorWalk::Change::Restarted:
            writer.pushArrowReset(BridgeCommands::modulatorTrail(runId));
            break;

        case ModulatorWalk::Change::None:
        case ModulatorWalk::Change::Advanced:
            break;
    }

    if (mod.isActive() && mod.walker.target.has_value()) {
        showModulatorNode(mod, nodes, runId, typeId);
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

    showModulatorArrow(dispatch, plan.modulator.current, plan.modulator.next, plan.modulator.danglingIndex);

    if (plan.modulator.alternative != nullptr) {
        const GraphSnapshot::Node* alternativeModulatorHost = nodes.find(plan.modulator.alternative->parentId);

        if (alternativeModulatorHost != nullptr) {
            showModulatorArrow(dispatch, plan.modulator.alternative, alternativeModulatorHost, plan.modulator.danglingIndex);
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
        writer.highlightNode(*displayedId, BridgeCommands::HighlightKind::Hide, runId, typeId);
    }
}

void TraversalDisplay::clearWalk(const TraversalLogic& traversal, NodeInfo::Id shownNodeId, int runId) noexcept [[clang::nonblocking]]
{
    const int removedTypeId = traversal.traversal.key.typeId;

    writer.highlightNode(shownNodeId, BridgeCommands::HighlightKind::Hide, runId, removedTypeId);

    if (traversal.primary.alternativeTarget.has_value()) {
        writer.highlightNode(*traversal.primary.alternativeTarget, BridgeCommands::HighlightKind::Hide, runId, removedTypeId);
    }

    if (traversal.mod.isActive()) {
        hideModulator(traversal.mod.walker, runId, removedTypeId);
    }

    writer.pushArrowReset(BridgeCommands::primaryTrail(runId));
    writer.pushArrowReset(BridgeCommands::modulatorTrail(runId));
}

void TraversalDisplay::showCounts(NodeInfo::Id sourceId, int sourceCount, const GraphSnapshot::NodeMap& nodes) noexcept [[clang::nonblocking]]
{
    const GraphSnapshot::Node* const sourceNode = nodes.find(sourceId);

    writer.pushCount(sourceId, 0, 1);

    if (sourceNode == nullptr) {
        return;
    }

    for (const GraphSnapshot::Connection& connection : sourceNode->connections) {
        const GraphSnapshot::Node* const childNode = nodes.find(connection.childId);

        if (childNode == nullptr || childNode->countLimit <= 0) {
            continue;
        }

        const int limit = childNode->countLimit;

        int fill = sourceCount % limit;

        if (fill == 0) {
            fill = limit;
        }

        writer.pushCount(connection.childId, fill, limit);
    }
}

void TraversalDisplay::showModulatorNode(const ModulatorWalk& mod, const GraphSnapshot::NodeMap& nodes, int runId, int typeId) noexcept [[clang::nonblocking]]
{
    std::optional<NodeInfo::Id> displayedId     = mod.walker.target;
    std::optional<NodeInfo::Id> lastDisplayedId = mod.walker.last;

    if (mod.walker.alternativeTarget.has_value()) {
        displayedId = mod.walker.alternativeTarget;
    }

    if (mod.walker.alternativeLast.has_value()) {
        lastDisplayedId = mod.walker.alternativeLast;
    }

    const GraphSnapshot::Node* const modulatorNode = nodes.find(mod.walker.target);
    const GraphSnapshot::Node* const displayedNode = nodes.find(displayedId);
    const GraphSnapshot::Node* const lastNode      = nodes.find(lastDisplayedId);

    if (modulatorNode != nullptr && displayedNode != nullptr) {
        writer.highlightNode(*displayedNode, BridgeCommands::HighlightKind::Show, runId, typeId);
    }

    if (lastNode != nullptr && lastDisplayedId != displayedId) {
        writer.highlightNode(*lastNode, BridgeCommands::HighlightKind::Hide, runId, typeId);
    }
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

    writer.send(BridgeCommands::ArrowCommand { .parentNodeId = sourceId, .target = target, .durationMs = dispatch.wallClockMs,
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
        writer.pushArrowReset(BridgeCommands::modulatorTrail(dispatch.runId));

        return;
    }

    if (nextModulatorTarget != nullptr) {
        target = nextModulatorTarget->nodeID;
    }
    else {
        target = BridgeCommands::DanglingArrow { *danglingIndex };
    }

    writer.send(BridgeCommands::ArrowCommand { .parentNodeId = modulatorNode->nodeID, .target = target, .durationMs = dispatch.wallClockMs,
                                               .trailId = BridgeCommands::modulatorTrail(dispatch.runId), .traversalId = dispatch.typeId,
                                               .source = dispatch.source });
}
