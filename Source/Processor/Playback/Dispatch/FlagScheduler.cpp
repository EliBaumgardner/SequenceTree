module SequenceTree.Processor;

FlagScheduler::FlagScheduler(TraversalDispatcher& owner, AudioUIBridge& bridgeRef)
    : dispatcher(owner),
      bridge    (bridgeRef)
{
}

void FlagScheduler::dispatchFlags(const NoteDispatch& dispatch, int parentCount, const DispatchContext& context) noexcept [[clang::nonblocking]]
{
    const ChildSelector& selector = dispatch.traversal.childSelector;

    const TraversalInfo::Key hostKey = dispatch.traversal.traversal.key;

    const RuleContext flagContext { context.nodes, dispatch.node, parentCount, hostKey, &ChildSelector::isTraversalFlag, selector.nodeState, 0,
                                    ArrowUse::Attached };

    for (const GraphSnapshot::Connection& connection : dispatch.node.connections) {
        const GraphSnapshot::Node* const flagNode = flagContext.eligibleChild(connection);

        if (flagNode == nullptr || parentCount % flagNode->countLimit != 0) {
            continue;
        }

        if (! selector.random.occurs(flagNode->nodeID, StepRandom::Draw::Flag, flagNode->probability)) {
            continue;
        }

        const double delayMs      = connection.duration.value_or(0.0);
        const double delaySamples = (delayMs / NodeInfo::millisecondsPerSecond) * context.sampleRate / dispatch.tempoMultiplier;

        PendingFlag flag { .flagNodeId = flagNode->nodeID, .remainingSamples = dispatch.sample, .hostKey = hostKey, .active = true };

        if (delayMs <= 0) {
            fireFlag(flag, context);

            continue;
        }

        flag.remainingSamples += delaySamples;

        queueFlag(flag, dispatch.sample, context);
    }
}

void FlagScheduler::advance(int numSamples) noexcept [[clang::nonblocking]]
{
    for (PendingFlag& pending : pendingFlags) {
        if (pending.active) {
            pending.remainingSamples -= numSamples;
        }
    }
}

void FlagScheduler::clear() noexcept [[clang::nonblocking]]
{
    for (PendingFlag& pending : pendingFlags) {
        pending.active = false;
    }
}

bool FlagScheduler::fireNextDue(double before, const DispatchContext& context) noexcept [[clang::nonblocking]]
{
    PendingFlag* earliest = nullptr;

    for (PendingFlag& pending : pendingFlags) {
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

    const PendingFlag due = *earliest;

    earliest->active = false;

    fireFlag(due, context);

    return true;
}

void FlagScheduler::queueFlag(const PendingFlag& flag, double hostSample, const DispatchContext& context) noexcept [[clang::nonblocking]]
{
    const auto slot = std::ranges::find(pendingFlags, false, &PendingFlag::active);

    PendingFlag rushedFlag = flag;

    if (slot != pendingFlags.end()) {
        *slot = flag;

        return;
    }

    if (context.output == NoteOutput::Heard) {
        bridge.flagStartsRushed.store(true);
        bridge.consoleFlagStartsRushed.store(true);
    }

    rushedFlag.remainingSamples = hostSample;

    fireFlag(rushedFlag, context);
}

void FlagScheduler::fireFlag(const PendingFlag& flag, const DispatchContext& context) noexcept [[clang::nonblocking]]
{
    const GraphSnapshot::Node* const flagNode = context.nodes.find(flag.flagNodeId);

    if (flagNode == nullptr || flagNode->nodeType != NodeInfo::Kind::TraversalFlag) {
        return;
    }

    const TraversalInfo::Settings& named = flagNode->flag.traversal;

    const GraphSnapshot::Node* const startNode = context.nodes.find(flagNode->flag.targetId);

    if (named.key.typeId <= 0) {
        return;
    }

    if (flagNode->flag.removesTraversal) {
        stopRuns(named.key, context.traversalMap);

        return;
    }

    if (startNode == nullptr || flag.hostKey == named.key) {
        return;
    }

    dispatcher.startRun({ .startNode = *startNode, .traversal = named, .runtime = { .asFlag = true, .sourceNodeId = flagNode->nodeID },
                          .sample = flag.remainingSamples }, context);
}

void FlagScheduler::stopRuns(const TraversalInfo::Key& key, TraversalPool& runs) noexcept [[clang::nonblocking]]
{
    for (auto& [runId, instance] : runs.entries()) {
        if (instance.logic.traversal.key != key || ! instance.logic.shouldTraverse()) {
            continue;
        }

        instance.runtime.stopRequested = true;
    }
}
