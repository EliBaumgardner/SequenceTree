module SequenceTree.Processor;

import "Libraries/JuceProcessor.h";
import SequenceTree.Core;
import std;

FlagScheduler::FlagScheduler(TraversalDispatcher& owner, AudioUIBridge& bridgeRef)
    : dispatcher(owner),
      bridge    (bridgeRef)
{
}

void FlagScheduler::dispatchFlags(const GraphSnapshot::Node& node, const TraversalInfo::Key& hostKey, int parentCount, const NoteScheduler::NoteTiming& timing,
                                  const DispatchContext& context) noexcept [[clang::nonblocking]]
{
    for (const GraphSnapshot::Connection& connection : node.connections) {
        const NodeInfo::Id childId = connection.childId;

        const GraphSnapshot::Node* childNode = context.nodes.find(childId);

        const std::vector<TraversalInfo::Key>& disabled = connection.disabledTraversals;

        if (childNode == nullptr) {
            continue;
        }

        const GraphSnapshot::Node& flagNode = *childNode;

        if (flagNode.nodeType != NodeInfo::Kind::TraversalFlag) {
            continue;
        }

        if (flagNode.countLimit <= 0 || parentCount % flagNode.countLimit != 0) {
            continue;
        }

        if (std::ranges::find(disabled, hostKey) != disabled.end()) {
            continue;
        }

        if (flagNode.flag.removesTraversal) {
            queueRemoval(flagNode, timing.runId, hostKey, context.traversalMap);

            continue;
        }

        const double delayMs = connection.duration.value_or(0.0);

        if (delayMs <= 0) {
            startFlagTraversal(flagNode, hostKey, timing.sample, context);

            continue;
        }

        const double delaySamples = (delayMs / NodeInfo::millisecondsPerSecond) * context.sampleRate / timing.tempoMultiplier;

        const PendingStart delayedStart { .flagNodeId = flagNode.nodeID, .remainingSamples = delaySamples + timing.sample, .hostKey = hostKey, .active = true };

        queueStart(flagNode, delayedStart, timing.sample, context);
    }
}

void FlagScheduler::advance(int numSamples) noexcept [[clang::nonblocking]]
{
    for (PendingStart& pending : pendingStarts) {
        if (pending.active) {
            pending.remainingSamples -= numSamples;
        }
    }
}

void FlagScheduler::clear() noexcept [[clang::nonblocking]]
{
    for (PendingStart& pending : pendingStarts) {
        pending.active = false;
    }
}

bool FlagScheduler::startNextDue(double before, const DispatchContext& context) noexcept [[clang::nonblocking]]
{
    PendingStart* earliest = nullptr;

    for (PendingStart& pending : pendingStarts) {
        if (!pending.active || pending.remainingSamples >= before) {
            continue;
        }

        if (earliest == nullptr || pending.remainingSamples < earliest->remainingSamples) {
            earliest = &pending;
        }
    }

    if (earliest == nullptr) {
        return false;
    }

    const PendingStart due = *earliest;

    earliest->active       = false;

    const GraphSnapshot::Node* flagEntry = context.nodes.find(due.flagNodeId);

    if (flagEntry == nullptr) {
        return true;
    }

    const GraphSnapshot::Node& flagNode = *flagEntry;

    if (flagNode.nodeType != NodeInfo::Kind::TraversalFlag || flagNode.flag.removesTraversal) {
        return true;
    }

    startFlagTraversal(flagNode, due.hostKey, due.remainingSamples, context);

    return true;
}

void FlagScheduler::queueRemoval(const GraphSnapshot::Node& flagNode, int hostRunId, const TraversalInfo::Key& hostKey,
                                 TraversalPool& traversalMap)
{
    const TraversalInfo::Key targetKey = flagNode.flag.traversal.key;

    TraversalPool::Instance* const hostInstance = traversalMap.find(hostRunId);

    if (targetKey.typeId <= 0) {
        return;
    }

    if (!(hostKey == targetKey)) {
        return;
    }

    if (hostInstance == nullptr) {
        return;
    }

    hostInstance->runtime.pendingRemoval = true;
}

void FlagScheduler::queueStart(const GraphSnapshot::Node& flagNode, const PendingStart& start, double sample, const DispatchContext& context)
{
    const bool isHeard = context.output == NoteOutput::Heard;

    PendingStart* slot = nullptr;

    for (PendingStart& pending : pendingStarts) {
        if (!pending.active) {
            slot = &pending;

            break;
        }
    }

    if (slot == nullptr) {
        if (isHeard) {
            bridge.flagStartsRushed.store(true);
            bridge.consoleFlagStartsRushed.store(true);
        }

        startFlagTraversal(flagNode, start.hostKey, sample, context);

        return;
    }

    *slot = start;
}

void FlagScheduler::startFlagTraversal(const GraphSnapshot::Node& flagNode, const TraversalInfo::Key& hostKey, double sample,
                                       const DispatchContext& context)
{
    const TraversalInfo::Key spawnKey = flagNode.flag.traversal.key;

    const GraphSnapshot::Node* startEntry = context.nodes.find(flagNode.flag.targetId);

    if (spawnKey.typeId <= 0) {
        return;
    }

    if (hostKey == spawnKey) {
        return;
    }

    if (startEntry == nullptr) {
        return;
    }

    const GraphSnapshot::Node& startNode = *startEntry;

    const NodeInfo::Id rootId = startNode.graphID;

    const std::optional<int> existingRunId = context.traversalMap.findRunFor(rootId, spawnKey);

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

    TraversalPool::Instance* instance = dispatcher.prepareTraversal(runId, rootId, startNode.nodeID, flagNode.flag.traversal, context);

    if (instance == nullptr) {
        return;
    }

    instance->runtime.asFlag       = true;
    instance->runtime.sourceNodeId = flagNode.nodeID;

    bridge.highlightNode(startNode, BridgeCommands::HighlightKind::Show, runId, instance->logic.traversal.key.typeId);

    dispatcher.pushNote(startNode, runId, context, sample);
}
