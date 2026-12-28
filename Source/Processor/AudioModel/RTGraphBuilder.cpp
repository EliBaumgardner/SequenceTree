module SequenceTree.Processor;

RTGraphBuilder::RTGraphBuilder(GraphState& graphState, OrnamentLibraries& ornamentLibraries, AudioSnapshotPublisher& snapshots)
    : graphState       (graphState),
      ornamentLibraries(ornamentLibraries),
      snapshots        (snapshots),
      converter        (graphState, ornamentLibraries)
{
}

void RTGraphBuilder::rebuildAllGraphs()
{
    std::vector<int> rootlessGraphIds;

    cancelPendingUpdate();

    pending = {};

    for (const int graphId : builtGraphIds) {
        if (graphState.nodeIndex.find(graphId).getType() != ValueTreeIdentifiers::RootNodeData) {
            rootlessGraphIds.push_back(graphId);
        }
    }

    for (const int graphId : rootlessGraphIds) {
        discardGraph(graphId);
    }

    for (int i = 0; i < graphState.nodeMap.getNumChildren(); ++i) {
        juce::ValueTree node = graphState.nodeMap.getChild(i);

        if (node.getType() == ValueTreeIdentifiers::RootNodeData) {
            makeRTGraph(node);
        }
    }

    publishQueuedGraphs({});
}

void RTGraphBuilder::valueTreeChildAdded(juce::ValueTree& parent, juce::ValueTree& child)
{
    if (parent.getType() == ValueTreeIdentifiers::NodeMap) {
        const int addedId = JuceKit::CanvasTree::idOf(child);

        pending.addedNodeIds.insert(addedId);

        triggerAsyncUpdate();
        return;
    }

    rememberStructureChange(parent, child);
}

void RTGraphBuilder::valueTreeChildRemoved(juce::ValueTree& parent, juce::ValueTree& child, int)
{
    if (parent.getType() == ValueTreeIdentifiers::NodeMap) {
        const NodeProperties removed(child);

        const int rootNodeId = removed.rootNodeId;

        if (rootNodeId != 0) {
            pending.rebuildRootIds.insert(rootNodeId);
            triggerAsyncUpdate();
        }

        return;
    }

    rememberStructureChange(parent, child);
}

void RTGraphBuilder::valueTreePropertyChanged(juce::ValueTree& tree, const juce::Identifier& propertyIdentifier)
{
    juce::ValueTree ornamentFigure = tree;

    DocumentSchema::PlaybackUpdate update = DocumentSchema::playbackUpdateOf(propertyIdentifier);

    if (tree.getRoot() == ornamentLibraries.libraries) {
        while (ornamentFigure.isValid() && ornamentFigure.getType() != ValueTreeIdentifiers::OrnamentFigure) {
            ornamentFigure = ornamentFigure.getParent();
        }

        if (ornamentFigure.getParent().getType() == ValueTreeIdentifiers::OrnamentData) {
            pending.ornamentsChanged = true;

            triggerAsyncUpdate();
        }

        return;
    }

    if (propertyIdentifier == JuceKit::CanvasIdentifiers::XPosition || propertyIdentifier == JuceKit::CanvasIdentifiers::YPosition
        || propertyIdentifier == JuceKit::CanvasIdentifiers::ArrowTipX || propertyIdentifier == JuceKit::CanvasIdentifiers::ArrowTipY) {
        update = DocumentSchema::PlaybackUpdate::RefreshDurations;
    }

    switch (update) {
        case DocumentSchema::PlaybackUpdate::None:             return;
        case DocumentSchema::PlaybackUpdate::RebuildGraph:     rememberOwners(tree, {});                                            return;
        case DocumentSchema::PlaybackUpdate::RefreshDurations: rememberOwners({}, tree);                                            return;
        case DocumentSchema::PlaybackUpdate::RefreshTraversal: pending.traversalIds.insert(TraversalProperties(tree).traversalId); break;
    }

    triggerAsyncUpdate();
}

void RTGraphBuilder::publishQueuedGraphs(std::span<const int> durationRefreshNodeIds)
{
    const auto sharedRoots = sharedGraphIds;

    std::vector<GraphUpdate> updates;

    for (const int rootId : sharedRoots) {
        const NodeInfo::Id sharedRootId { rootId };

        const auto queued = [sharedRootId](const GraphUpdate& update) { return update.graphId == sharedRootId; };

        if (! queuedGraphs.empty() && std::ranges::none_of(queuedGraphs, queued)) {
            makeRTGraph(graphState.nodeIndex.find(rootId));
        }
    }

    std::vector<std::shared_ptr<const GraphSnapshot::Node>> refreshedNodes = refreshedDurations(durationRefreshNodeIds);

    if (queuedGraphs.empty() && refreshedNodes.empty()) {
        return;
    }

    updates.swap(queuedGraphs);

    snapshots.publishGraphs(std::move(updates), std::move(refreshedNodes));
}

void RTGraphBuilder::handleAsyncUpdate()
{
    PendingChanges changes;
    std::swap(changes, pending);

    for (int nodeId : changes.addedNodeIds) {
        if (! graphState.nodeIndex.find(nodeId).isValid()) {
            continue;
        }

        changes.rebuildNodeIds.insert(nodeId);

        const std::span<const int> parentIds = graphState.nodeIndex.parentsOf(nodeId);

        changes.rebuildNodeIds.insert(parentIds.begin(), parentIds.end());
    }

    for (int nodeId : changes.rebuildNodeIds) {
        const NodeProperties node(graphState.nodeIndex.find(nodeId));

        const int rootNodeId = node.rootNodeId;

        if (rootNodeId != 0) {
            changes.rebuildRootIds.insert(rootNodeId);
        }
    }

    for (int rootNodeId : changes.rebuildRootIds) {
        const juce::ValueTree rootNodeTree = graphState.nodeIndex.find(rootNodeId);

        if (rootNodeTree.isValid()) {
            makeRTGraph(rootNodeTree);
        }
        else {
            discardGraph(rootNodeId);
        }
    }

    for (int traversalId : changes.traversalIds) {
        makeRTGraph(graphState.traversals.map.getChildWithProperty(ValueTreeIdentifiers::TraversalId, traversalId));
    }

    if (changes.ornamentsChanged) {
        rebuildAllGraphs();
    }
    else {
        publishQueuedGraphs(changes.durationRefreshNodeIds);
    }
}

void RTGraphBuilder::makeRTGraph(const juce::ValueTree& nodeValueTree)
{
    if (!nodeValueTree.isValid()) {
        return;
    }

    if (nodeValueTree.getType() == ValueTreeIdentifiers::TraversalData) {
        const TraversalProperties traversal(nodeValueTree);

        rebuildGraphsForTraversal(traversal.traversalId);

        return;
    }

    if (nodeValueTree.getType() == JuceKit::CanvasIdentifiers::DanglingArrow) {
        makeRTGraph(nodeValueTree.getParent().getParent());
        return;
    }

    const NodeProperties properties(nodeValueTree);

    int rootNodeId = properties.rootNodeId;

    if (rootNodeId == 0) {
        return;
    }

    juce::ValueTree rootNodeValueTree = graphState.nodeIndex.find(rootNodeId);

    if (!rootNodeValueTree.isValid()) {
        discardGraph(rootNodeId);
        return;
    }

    GraphSnapshot::NodeMap graphNodes = converter.convert(rootNodeValueTree);

    const NodeInfo::Id rootId { rootNodeId };

    const auto foreignNode = [rootId](const auto& node) { return node->graphID != rootId; };

    if (std::ranges::any_of(graphNodes.sortedById, foreignNode)) {
        sharedGraphIds.insert(rootNodeId);
    }
    else {
        sharedGraphIds.erase(rootNodeId);
    }

    builtGraphIds.insert(rootNodeId);

    queueGraph(rootNodeId, std::move(graphNodes));
}

void RTGraphBuilder::discardGraph(int graphId)
{
    builtGraphIds.erase(graphId);
    sharedGraphIds.erase(graphId);

    queueGraph(graphId, GraphSnapshot::NodeMap{});
}

void RTGraphBuilder::queueGraph(int graphId, GraphSnapshot::NodeMap graphNodes)
{
    const NodeInfo::Id queuedGraphId { graphId };

    std::erase_if(queuedGraphs, [queuedGraphId](const GraphUpdate& queued) { return queued.graphId == queuedGraphId; });

    queuedGraphs.push_back({ queuedGraphId, std::move(graphNodes) });
}

void RTGraphBuilder::rebuildGraphsForTraversal(int traversalId)
{
    juce::ValueTree nodeMap = graphState.nodeMap;

    std::unordered_set<int> rootsToRebuild;

    for (int i = 0; i < nodeMap.getNumChildren(); ++i) {
        juce::ValueTree node = nodeMap.getChild(i);

        if (node.getType() == ValueTreeIdentifiers::RootNodeData) {
            juce::ValueTree traversalChildrenIds = node.getChildWithName(ValueTreeIdentifiers::TraversalChildrenIds);

            if (traversalChildrenIds.getChildWithProperty(ValueTreeIdentifiers::TraversalId, traversalId).isValid()) {
                const NodeProperties root(node);

                const int rootId = root.rootNodeId;

                rootsToRebuild.insert(rootId);
            }
        }
        else if (node.getType() == ValueTreeIdentifiers::TraversalFlagData) {
            const NodeProperties flag(node);

            const int flagValue = flag.traversalFlagValue;
            const int rootId    = flag.rootNodeId;

            if (std::abs(flagValue) == traversalId) {
                rootsToRebuild.insert(rootId);
            }
        }
    }

    for (int rootId : rootsToRebuild) {
        makeRTGraph(graphState.nodeIndex.find(rootId));
    }
}

void RTGraphBuilder::collectDurationRefreshTargets(std::span<const int> nodeIds)
{
    durationRefreshScratch.clear();

    auto addTarget = [this](int targetId) {
        if (! std::ranges::contains(durationRefreshScratch, targetId)) {
            durationRefreshScratch.push_back(targetId);
        }
    };

    for (const int nodeId : nodeIds) {
        addTarget(nodeId);

        for (const int childId : JuceKit::CanvasTree::targetsOf(graphState.nodeIndex.find(nodeId))) {
            const juce::ValueTree childTree = graphState.nodeIndex.find(childId);

            if (childTree.isValid() && NodeInfo::kindTraits[GraphState::kindOf(childTree)].isAlternative) {
                addTarget(childId);
            }
        }

        for (const int parentId : graphState.nodeIndex.parentsOf(nodeId)) {
            addTarget(parentId);
        }
    }
}

void RTGraphBuilder::rememberStructureChange(const juce::ValueTree& parent, const juce::ValueTree& child)
{
    juce::ValueTree graphOwner;
    juce::ValueTree reshapedNode;

    if (parent.getRoot() == ornamentLibraries.libraries) {
        if (child.getType() != ValueTreeIdentifiers::PublishedOrnament) {
            pending.ornamentsChanged = true;

            triggerAsyncUpdate();
        }

        return;
    }

    if (parent.getType() == JuceKit::CanvasIdentifiers::NodeChildrenIds) {
        graphOwner = parent.getParent();
    }
    else if (parent.getType() == ValueTreeIdentifiers::TraversalChildrenIds
          || parent.getType() == ValueTreeIdentifiers::DisabledTraversalIds) {
        graphOwner = parent;
    }
    else if (child.getType() == JuceKit::CanvasIdentifiers::DanglingArrows) {
        reshapedNode = parent;
    }
    else if (child.getType() == JuceKit::CanvasIdentifiers::DanglingArrow) {
        reshapedNode = parent.getParent();
    }

    rememberOwners(graphOwner, reshapedNode);
}

static std::optional<int> owningNodeId(juce::ValueTree tree)
{
    while (tree.isValid()) {
        const NodeProperties owner(tree);

        if (! owner.rootNodeId.isUsingDefault()) {
            return JuceKit::CanvasTree::idOf(tree);
        }

        tree = tree.getParent();
    }

    return std::nullopt;
}

void RTGraphBuilder::rememberOwners(const juce::ValueTree& rebuilt, const juce::ValueTree& reshaped)
{
    const std::optional<int> rebuiltNodeId  = owningNodeId(rebuilt);
    const std::optional<int> reshapedNodeId = owningNodeId(reshaped);

    if (rebuiltNodeId.has_value()) {
        pending.rebuildNodeIds.insert(*rebuiltNodeId);
    }

    if (reshapedNodeId.has_value()) {
        pending.durationRefreshNodeIds.push_back(*reshapedNodeId);
    }

    triggerAsyncUpdate();
}

std::vector<std::shared_ptr<const GraphSnapshot::Node>> RTGraphBuilder::refreshedDurations(std::span<const int> nodeIds)
{
    const std::unique_ptr<Snapshot> published = snapshots.beginEdit();

    std::vector<std::shared_ptr<const GraphSnapshot::Node>> refreshedNodes;

    if (nodeIds.empty() || published->globalNodes == nullptr) {
        return refreshedNodes;
    }

    collectDurationRefreshTargets(nodeIds);

    for (int targetId : durationRefreshScratch) {
        const NodeInfo::Id targetNodeId { targetId };

        const juce::ValueTree targetTree = graphState.nodeIndex.find(targetId);

        const GraphSnapshot::Node* const publishedNode = published->globalNodes->find(targetNodeId);

        const auto replaces = [targetNodeId, publishedNode](const GraphUpdate& queued) {
            const bool rebuildsNode = std::ranges::contains(queued.nodes.sortedById, targetNodeId, GraphSnapshot::NodeMap::idOf);

            return rebuildsNode || queued.graphId == publishedNode->graphID;
        };

        if (! targetTree.isValid() || publishedNode == nullptr || std::ranges::any_of(queuedGraphs, replaces)) {
            continue;
        }

        auto refreshedNode = std::make_shared<GraphSnapshot::Node>(*publishedNode);

        converter.fillDurationMap(targetTree, *refreshedNode);

        refreshedNodes.push_back(std::move(refreshedNode));
    }

    return refreshedNodes;
}
