module SequenceTree.Processor;

import "Libraries/JuceProcessor.h";
import SequenceTree.Core;
import std;

CrossRootScheduler::CrossRootScheduler(TraversalDispatcher& owner, NoteScheduler& s, AudioUIBridge& b)
    : dispatcher(owner),
      scheduler (s),
      bridge    (b)
{
}

void CrossRootScheduler::scheduleConnections(const NoteDispatch& dispatch, const DispatchContext& context) noexcept [[clang::nonblocking]]
{
    const GraphSnapshot::Node&    node  = dispatch.node;
    const GraphSnapshot::NodeMap& nodes = context.nodes;

    TraversalLogic& traversal = dispatch.traversal;

    if (node.nodeType != NodeInfo::Kind::Node && node.nodeType != NodeInfo::Kind::Root) {
        return;
    }

    traversal.advanceCrossTreeCounts(nodes, crossTreeScratch);

    const AlternativeVoice activeVoice = traversal.childSelector.nodeState.getVoice(node.nodeID);

    const NodeInfo::Id* const activeAlternativeId = std::get_if<NodeInfo::Id>(&activeVoice);

    for (NodeInfo::Id crossTreeRootId : crossTreeScratch)
    {
        const GraphSnapshot::Node* crossTreeNode = nodes.find(crossTreeRootId);

        double connectionDuration = NodeInfo::defaultNoteDurationMs;

        NodeInfo::Id progressSourceId = node.nodeID;

        if (crossTreeNode == nullptr) {
            continue;
        }

        const GraphSnapshot::Node& crossTreeRoot = *crossTreeNode;

        if (context.traversalMap.hasAllRegisteredRunsOnTree(crossTreeRoot)) {
            continue;
        }

        bridge.highlightNode(crossTreeRoot, BridgeCommands::HighlightKind::Show, dispatch.runId, dispatch.typeId);

        const GraphSnapshot::Connection* const crossTreeConnection = node.findConnection(crossTreeRootId);

        if (crossTreeConnection != nullptr && crossTreeConnection->duration.has_value()) {
            connectionDuration = *crossTreeConnection->duration;
        }
        else if (activeAlternativeId != nullptr) {
            const GraphSnapshot::Node* altNode = nodes.find(*activeAlternativeId);

            if (altNode != nullptr) {
                const GraphSnapshot::Connection* const alternativeConnection = altNode->findConnection(crossTreeRootId);

                if (alternativeConnection != nullptr && alternativeConnection->duration.has_value()) {
                    connectionDuration = *alternativeConnection->duration;
                    progressSourceId   = *activeAlternativeId;
                }
            }
        }

        const NoteScheduler::NoteTiming connectionTiming { .runId = dispatch.runId, .duration = connectionDuration, .sample = dispatch.sample,
                                                           .tempoMultiplier = dispatch.tempoMultiplier };

        NoteScheduler::NoteVoicing crossTreeVoicing;

        NotePlan::applyBaseVoicing(crossTreeVoicing, traversal.traversal, context, traversal.traversal.transpose);

        scheduler.scheduleNote(crossTreeRoot, NoteScheduler::NoteRole::Stepping, NoteScheduler::NoteTrigger::Connection, connectionTiming, context,
                               crossTreeVoicing);

        const double wallClockDuration = connectionDuration / dispatch.tempoMultiplier;

        const int wallClockMs = static_cast<int>(juce::jlimit(0.0, NodeInfo::maximumDurationMs, wallClockDuration));

        bridge.send(BridgeCommands::ArrowCommand { .kind = BridgeCommands::ArrowKind::Connection, .parentNodeId = progressSourceId,
                                                   .target = crossTreeRootId, .durationMs = wallClockMs,
                                                   .trailId = BridgeCommands::primaryTrail(dispatch.runId), .traversalId = dispatch.typeId,
                                                   .source = dispatch.source });
    }
}

void CrossRootScheduler::finishConnection(NodeInfo::Id rootNodeId, const TraversalLogic& hostTraversal, int runId, const DispatchContext& context, double sample) noexcept [[clang::nonblocking]]
{
    const GraphSnapshot::Node* rootNode = context.nodes.find(rootNodeId);

    bridge.highlightNode(rootNodeId, BridgeCommands::HighlightKind::Hide, runId, hostTraversal.traversal.key.typeId);

    if (!hostTraversal.shouldTraverse()) {
        return;
    }

    if (rootNode == nullptr) {
        return;
    }

    const GraphSnapshot::Node& targetRootNode = *rootNode;

    if (context.traversalMap.hasAllRegisteredRunsOnTree(targetRootNode)) {
        return;
    }

    for (const TraversalInfo::Settings& registeredTraversal : targetRootNode.traversals) {
        startTraversal(targetRootNode, registeredTraversal, sample, context);
    }
}

void CrossRootScheduler::startTraversal(const GraphSnapshot::Node& targetRootNode, const TraversalInfo::Settings& traversal, double sample, const DispatchContext& context)
{
    const NodeInfo::Id rootId = targetRootNode.nodeID;

    const std::optional<int> existingRunId = context.traversalMap.findRunFor(rootId, traversal.key);

    int runId = 0;

    if (! existingRunId.has_value()) {
        runId = context.traversalMap.nextRunId();
    }
    else {
        runId = *existingRunId;

        const TraversalPool::Instance* const existingInstance = context.traversalMap.find(runId);

        if (existingInstance != nullptr && existingInstance->logic.shouldTraverse()) {
            return;
        }
    }

    TraversalPool::Instance* instance = dispatcher.prepareTraversal(runId, rootId, rootId, traversal, context);

    if (instance == nullptr) {
        return;
    }

    instance->runtime.asCrossTree = true;

    bridge.highlightNode(targetRootNode, BridgeCommands::HighlightKind::Show, runId, traversal.key.typeId);

    dispatcher.pushNote(targetRootNode, runId, context, sample);
}
