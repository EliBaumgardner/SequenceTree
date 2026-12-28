module SequenceTree.Processor;

void AudioSnapshotPublisher::publish(std::unique_ptr<Snapshot> snapshot)
{
    if (restoring) {
        heldSnapshot = std::move(snapshot);

        return;
    }

    handOff.publish(std::move(snapshot));
}

void AudioSnapshotPublisher::publishScript(std::shared_ptr<ScriptProgram> script, int ruleId)
{
    auto edit = beginEdit();

    edit->traversalScript = std::move(script);
    edit->scriptRuleId    = ruleId;

    publish(std::move(edit));
}

void AudioSnapshotPublisher::publishGraphs(std::vector<GraphUpdate> updates, std::vector<std::shared_ptr<const GraphSnapshot::Node>> refreshedNodes)
{
    auto edit   = beginEdit();
    auto merged = std::make_shared<GraphSnapshot::NodeMap>();

    std::unordered_set<NodeInfo::Id> replacedGraphIds;

    std::vector<std::shared_ptr<const GraphSnapshot::Node>> replacementNodes;

    for (GraphUpdate& update : updates) {
        replacedGraphIds.insert(update.graphId);

        std::ranges::move(update.nodes.sortedById, std::back_inserter(replacementNodes));
    }

    std::ranges::move(refreshedNodes, std::back_inserter(replacementNodes));

    std::ranges::sort(replacementNodes, {}, GraphSnapshot::NodeMap::idOf);

    const auto duplicates = std::ranges::unique(replacementNodes, {}, GraphSnapshot::NodeMap::idOf);

    replacementNodes.erase(duplicates.begin(), duplicates.end());

    mergeReplacementNodes(*edit, *merged, replacementNodes, replacedGraphIds);

    merged->startRootId = findStartRootId(*merged);
    edit->globalNodes   = std::move(merged);

    publish(std::move(edit));
}

void AudioSnapshotPublisher::finishRestore(std::shared_ptr<ScriptProgram> script, int ruleId)
{
    auto edit = beginEdit();

    heldSnapshot.reset();

    ++edit->restoreCount;

    restoring             = false;
    edit->traversalScript = std::move(script);
    edit->scriptRuleId    = ruleId;

    publish(std::move(edit));
}

std::unique_ptr<Snapshot> AudioSnapshotPublisher::beginEdit() const
{
    if (heldSnapshot != nullptr) {
        return std::make_unique<Snapshot>(*heldSnapshot);
    }

    if (handOff.published != nullptr) {
        return std::make_unique<Snapshot>(*handOff.published);
    }

    return std::make_unique<Snapshot>();
}

std::optional<NodeInfo::Id> AudioSnapshotPublisher::findStartRootId(const GraphSnapshot::NodeMap& nodes)
{
    std::vector<NodeInfo::Id> linkedRootIds;

    auto isGraphRoot = [](const GraphSnapshot::Node& node) {
        return node.nodeID == node.graphID && node.nodeType == NodeInfo::Kind::Root;
    };

    for (const auto& node : nodes.sortedById) {
        for (const GraphSnapshot::Connection& connection : node->connections) {
            const NodeInfo::Id childId = connection.childId;

            const GraphSnapshot::Node* const childNode = nodes.find(childId);

            if (childNode != nullptr && isGraphRoot(*childNode)) {
                linkedRootIds.push_back(childId);
            }
        }
    }

    std::ranges::sort(linkedRootIds);

    for (const auto& node : nodes.sortedById) {
        if (isGraphRoot(*node) && !std::ranges::binary_search(linkedRootIds, node->nodeID)) {
            return node->nodeID;
        }
    }

    for (const auto& node : nodes.sortedById) {
        if (isGraphRoot(*node)) {
            return node->nodeID;
        }
    }

    return std::nullopt;
}

void AudioSnapshotPublisher::mergeReplacementNodes(const Snapshot& edit, GraphSnapshot::NodeMap& merged, std::vector<std::shared_ptr<const GraphSnapshot::Node>>& replacementNodes,
                                                   const std::unordered_set<NodeInfo::Id>& replacedGraphIds)
{
    if (edit.globalNodes == nullptr) {
        merged.sortedById = std::move(replacementNodes);
    }
    else {
        auto isOutsideGraphs = [&replacedGraphIds](const std::shared_ptr<const GraphSnapshot::Node>& node) { return ! replacedGraphIds.contains(node->graphID); };

        const std::size_t mergedCapacity = edit.globalNodes->sortedById.size() + replacementNodes.size();

        merged.sortedById.reserve(mergedCapacity);

        std::ranges::set_union(replacementNodes,
                               edit.globalNodes->sortedById | std::views::filter(isOutsideGraphs),
                               std::back_inserter(merged.sortedById),
                               {}, GraphSnapshot::NodeMap::idOf, GraphSnapshot::NodeMap::idOf);
    }
}

AudioSnapshotPublisher::RestoreScope::RestoreScope(AudioSnapshotPublisher& publisher)
    : publisher(publisher)
{
    publisher.restoring = true;
}

AudioSnapshotPublisher::RestoreScope::~RestoreScope()
{
    if (publisher.restoring) {
        publisher.finishRestore(nullptr, TraversalInfo::noActiveRuleId);
    }
}
