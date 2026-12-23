module SequenceTree.Processor;

CrossRootScheduler::CrossRootScheduler(TraversalDispatcher& owner, NoteScheduler& s, BridgeWriter& writer)
    : dispatcher(owner),
      scheduler (s),
      writer    (writer)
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

    const GraphSnapshot::Node* const alternative = TraversalRule::voicedAlternative(nodes, traversal.childSelector.nodeState, node.nodeID);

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

        writer.highlightNode(crossTreeRoot, BridgeCommands::HighlightKind::Show, dispatch.runId, dispatch.typeId);

        const GraphSnapshot::Connection* const crossTreeConnection = node.findConnection(crossTreeRootId);

        if (crossTreeConnection != nullptr && crossTreeConnection->duration.has_value()) {
            connectionDuration = *crossTreeConnection->duration;
        }
        else if (alternative != nullptr) {
            const GraphSnapshot::Connection* const alternativeConnection = alternative->findConnection(crossTreeRootId);

            if (alternativeConnection != nullptr && alternativeConnection->duration.has_value()) {
                connectionDuration = *alternativeConnection->duration;
                progressSourceId   = alternative->nodeID;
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

        writer.send(BridgeCommands::ArrowCommand { .kind = BridgeCommands::ArrowKind::Connection, .parentNodeId = progressSourceId,
                                                   .target = crossTreeRootId, .durationMs = wallClockMs,
                                                   .trailId = BridgeCommands::primaryTrail(dispatch.runId), .traversalId = dispatch.typeId,
                                                   .source = dispatch.source });
    }
}

void CrossRootScheduler::finishConnection(NodeInfo::Id rootNodeId, const TraversalLogic& hostTraversal, int runId, const DispatchContext& context, double sample) noexcept [[clang::nonblocking]]
{
    const GraphSnapshot::Node* rootNode = context.nodes.find(rootNodeId);

    writer.highlightNode(rootNodeId, BridgeCommands::HighlightKind::Hide, runId, hostTraversal.traversal.key.typeId);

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
        dispatcher.startRun({ .startNode = targetRootNode, .traversal = registeredTraversal, .runtime = { .asCrossTree = true }, .sample = sample }, context);
    }
}
