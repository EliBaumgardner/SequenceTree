module SequenceTree.Processor;

AudioSnapshotPublisher::~AudioSnapshotPublisher()
{
    stopTimer();
}

void AudioSnapshotPublisher::publish(std::shared_ptr<Snapshot> snapshot)
{
    static_assert(std::atomic<Snapshot*>::is_always_lock_free, "the audio thread must be able to read the snapshot without a lock");

    if (restoring) {
        heldSnapshot = std::move(snapshot);

        return;
    }

    snapshot->generation = ++snapshotGeneration;

    Snapshot* raw = snapshot.get();

    auto retired      = std::move(publishedSnapshot);
    publishedSnapshot = std::move(snapshot);

    currentSnapshot.store(raw, std::memory_order_seq_cst);

    const std::uint64_t retiredAtEpoch = blockEpoch.load(std::memory_order_seq_cst);

    const bool audioThreadInsideBlock = retiredAtEpoch % 2 != 0;

    if (retired != nullptr && audioThreadInsideBlock) {
        retiredSnapshots.push_back({ std::move(retired), retiredAtEpoch });
    }

    collectRetiredSnapshots();

    if (! retiredSnapshots.empty() && ! isTimerRunning()) {
        startTimer(retiredCheckMs);
    }
}

void AudioSnapshotPublisher::publishScript(std::shared_ptr<ScriptProgram> script, int ruleId)
{
    auto edit = beginEdit();

    edit->traversalScript = std::move(script);
    edit->scriptRuleId    = ruleId;

    publish(std::move(edit));
}

void AudioSnapshotPublisher::publishGraphs(std::vector<GraphUpdate> updates)
{
    auto edit = beginEdit();

    auto merged = std::make_shared<GraphSnapshot::NodeMap>();

    std::unordered_set<NodeInfo::Id> replacedGraphIds;

    std::vector<std::shared_ptr<const GraphSnapshot::Node>> replacementNodes;

    for (GraphUpdate& update : updates) {
        replacedGraphIds.insert(update.graphId);

        std::ranges::move(update.nodes.sortedById, std::back_inserter(replacementNodes));
    }

    std::ranges::sort(replacementNodes, {}, GraphSnapshot::NodeMap::idOf);

    const auto duplicates = std::ranges::unique(replacementNodes, {}, GraphSnapshot::NodeMap::idOf);

    replacementNodes.erase(duplicates.begin(), duplicates.end());

    mergeReplacementNodes(*edit, *merged, replacementNodes, replacedGraphIds);

    merged->startRootId = findStartRootId(*merged);

    edit->globalNodes = std::move(merged);

    publish(std::move(edit));
}

void AudioSnapshotPublisher::beginRestore()
{
    restoring = true;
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

std::shared_ptr<Snapshot> AudioSnapshotPublisher::beginEdit() const
{
    if (heldSnapshot != nullptr) {
        return std::make_shared<Snapshot>(*heldSnapshot);
    }

    if (publishedSnapshot != nullptr) {
        return std::make_shared<Snapshot>(*publishedSnapshot);
    }

    return std::make_shared<Snapshot>();
}

void AudioSnapshotPublisher::timerCallback()
{
    collectRetiredSnapshots();

    if (retiredSnapshots.empty()) {
        stopTimer();
    }
}

void AudioSnapshotPublisher::collectRetiredSnapshots()
{
    const std::uint64_t epoch = blockEpoch.load(std::memory_order_seq_cst);

    auto isUnreachableByAudioThread = [epoch](const RetiredSnapshot& entry) {
        return epoch > entry.retiredAtEpoch;
    };

    std::erase_if(retiredSnapshots, isUnreachableByAudioThread);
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
