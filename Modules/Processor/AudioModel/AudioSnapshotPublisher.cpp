module;

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <iterator>
#include <memory>
#include <ranges>
#include <unordered_set>
#include <utility>
#include <vector>

module SequenceTree.Processor;

import SequenceTree.Core;
import SequenceTree.Libraries;

AudioSnapshotPublisher::AudioSnapshotPublisher(TraversalRuleState& traversalRuleState)
    : traversalRuleState(traversalRuleState)
{
    traversalRuleState.rules.addListener(this);
    traversalRuleState.folders.addListener(this);
}

AudioSnapshotPublisher::~AudioSnapshotPublisher()
{
    stopTimer();

    traversalRuleState.rules.removeListener(this);
    traversalRuleState.folders.removeListener(this);

    pendingPublication.reset();

    if (compiler != nullptr) {
        compiler->removeAllJobs(true, -1);
    }
}

void AudioSnapshotPublisher::publish(std::shared_ptr<Snapshot> snapshot)
{
    static_assert(std::atomic<Snapshot*>::is_always_lock_free, "the audio thread must be able to read the snapshot without a lock");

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
}

void AudioSnapshotPublisher::publishScript(std::shared_ptr<ScriptProgram> script)
{
    auto edit = beginEdit();

    edit->traversalScript = std::move(script);

    publish(std::move(edit));
}

void AudioSnapshotPublisher::publishGraphs(std::vector<GraphUpdate> updates)
{
    auto edit = beginEdit();

    auto merged = std::make_shared<GraphSnapshot::NodeMap>();

    std::unordered_set<int> replacedGraphIds;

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

ScriptCompileResult AudioSnapshotPublisher::publishActiveTraversalRule()
{
    stopTimer();

    pendingPublication.reset();

    compiledRuleId     = traversalRuleState.activeRuleId;
    compiledRuleSource = traversalRuleState.activeRuleSource();

    ScriptCompileResult result = compileTraversalScript(compiledRuleSource.toStdString());

    publishCompiledRule(result);

    return result;
}

std::shared_ptr<AudioSnapshotPublisher::Compilation> AudioSnapshotPublisher::requestCompilation(int ruleId, const juce::String& source)
{
    constexpr int compilerThreads = 1;

    constexpr std::size_t stackBytes = 8u << 20;

    auto request = recentCompilation.lock();

    if (request != nullptr && request->ruleId == ruleId && request->source == source) {
        return request;
    }

    if (compiler == nullptr) {
        const auto options = juce::ThreadPoolOptions().withNumberOfThreads(compilerThreads).withThreadStackSizeBytes(stackBytes);

        compiler = std::make_unique<juce::ThreadPool>(options);
    }

    request = std::make_shared<Compilation>();

    request->ruleId   = ruleId;
    request->source   = source;
    recentCompilation = request;

    compiler->addJob([ticket = recentCompilation] {
        const auto job = ticket.lock();

        if (job == nullptr) {
            return;
        }

        try {
            job->result = compileTraversalScript(job->source.toStdString());
        }
        catch (const std::exception& error) {
            job->result.diagnostics.push_back({ error.what() });
        }

        job->ready.store(true, std::memory_order_release);
    });

    return request;
}

std::shared_ptr<Snapshot> AudioSnapshotPublisher::beginEdit() const
{
    auto edit = std::make_shared<Snapshot>();

    if (publishedSnapshot != nullptr) {
        edit->globalNodes       = publishedSnapshot->globalNodes;
        edit->traversalScript   = publishedSnapshot->traversalScript;
    }

    return edit;
}

void AudioSnapshotPublisher::valueTreeChildAdded(juce::ValueTree& parent, juce::ValueTree& child)
{
    publishChangedTraversalRule();
}

void AudioSnapshotPublisher::valueTreeChildRemoved(juce::ValueTree& parent, juce::ValueTree& child, int childIndex)
{
    publishChangedTraversalRule();
}

void AudioSnapshotPublisher::valueTreeChildOrderChanged(juce::ValueTree& parent, int oldIndex, int newIndex)
{
    publishChangedTraversalRule();
}

void AudioSnapshotPublisher::valueTreePropertyChanged(juce::ValueTree& tree, const juce::Identifier& property)
{
    const int changedRuleId = tree.getProperty(ArsNovaUI::CanvasIdentifiers::Id);
    const int liveRuleId    = traversalRuleState.activeRuleId;

    if (property != ValueTreeIdentifiers::RuleSource) {
        publishChangedTraversalRule();

        return;
    }

    if (changedRuleId == liveRuleId) {
        pendingPublication.reset();

        startTimer(sourceDebounceMs);
    }
}

void AudioSnapshotPublisher::timerCallback()
{
    const int liveRuleId = traversalRuleState.activeRuleId;

    stopTimer();

    if (pendingPublication == nullptr) {
        const juce::String source = traversalRuleState.activeRuleSource();

        if (compiledRuleId == liveRuleId && compiledRuleSource == source) {
            return;
        }

        pendingPublication = requestCompilation(liveRuleId, source);

        startTimer(resultPollMs);

        return;
    }

    if (!pendingPublication->ready.load(std::memory_order_acquire)) {
        startTimer(resultPollMs);

        return;
    }

    auto completed = std::move(pendingPublication);

    if (completed->ruleId != liveRuleId || completed->source != traversalRuleState.activeRuleSource()) {
        return;
    }

    compiledRuleId     = liveRuleId;
    compiledRuleSource = completed->source;

    publishCompiledRule(completed->result);
}

void AudioSnapshotPublisher::publishCompiledRule(const ScriptCompileResult& result)
{
    if (!result.succeeded()) {
        return;
    }

    recentCompilation.reset();

    publishScript(result.program);

    if (onScriptPublished != nullptr) {
        onScriptPublished(compiledRuleId, *result.program);
    }
}

void AudioSnapshotPublisher::publishChangedTraversalRule()
{
    const int liveRuleId = traversalRuleState.activeRuleId;

    const juce::String liveRuleSource = traversalRuleState.activeRuleSource();

    if (liveRuleId == compiledRuleId && isTimerRunning()) {
        return;
    }

    if (liveRuleId != compiledRuleId || liveRuleSource != compiledRuleSource) {
        publishActiveTraversalRule();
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

int AudioSnapshotPublisher::findStartRootId(const GraphSnapshot::NodeMap& nodes)
{
    std::vector<int> linkedRootIds;

    auto isGraphRoot = [](const GraphSnapshot::Node& node) {
        return node.nodeID == node.graphID && node.nodeType == NodeInfo::Kind::Root;
    };

    for (const auto& node : nodes.sortedById) {
        for (const GraphSnapshot::Connection& connection : node->connections) {
            const int childId = connection.childId;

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

    return -1;
}

void AudioSnapshotPublisher::mergeReplacementNodes(const Snapshot& edit, GraphSnapshot::NodeMap& merged, std::vector<std::shared_ptr<const GraphSnapshot::Node>>& replacementNodes,
                                                   const std::unordered_set<int>& replacedGraphIds)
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
