module SequenceTree.Processor;

import "JuceKit/TrustedNonblocking.h";

EventManager::EventManager(AudioUIBridge& bridge, NoteBudget& budget)
    : writer   (bridge),
      scheduler(budget)
{
}

void EventManager::scaleRemainingTimes(double ratio) noexcept [[clang::nonblocking]]
{
    scheduler.scaleTimes(ratio);

    for (FlagScheduler::PendingFlag& pending : dispatcher.flagScheduler.pendingFlags) {
        pending.remainingSamples *= ratio;
    }
}

void EventManager::followTempo(double tempoMultiplier) noexcept [[clang::nonblocking]]
{
    const double remainingScale = lastTempoMultiplier / tempoMultiplier;

    if (lastTempoMultiplier > 0.0 && tempoMultiplier != lastTempoMultiplier) {
        scaleRemainingTimes(remainingScale);
    }

    lastTempoMultiplier = tempoMultiplier;
}

bool EventManager::processEvents(int numSamples, const DispatchContext& context, double deadlineMs) noexcept [[clang::nonblocking]]
{
    const double blockLength  = static_cast<double>(numSamples);
    const double blockSeconds = blockLength / context.sampleRate;

    constexpr double halfSample = 0.5;

    const double nextBlock = blockLength - halfSample;

    const std::int64_t scriptSafepointAllowance = static_cast<std::int64_t>(scriptSafepointsPerSecond * blockSeconds);

    const std::int64_t& scriptSafepoints = context.traversalMap.scriptSafepoints;

    const bool hasDeadline = ! context.renderedOffline;

    context.traversalMap.scriptSafepoints = 0;

    if (checkedGraphGeneration != context.graphGeneration) {
        handleOrphanNotes(context);

        checkedGraphGeneration = context.graphGeneration;
    }

    for (int eventsProcessed = 0; eventsProcessed < maxEventsPerBlock; ++eventsProcessed)
    {
        const NoteScheduler::ActiveNote* const nextNote = scheduler.nextToExpire();

        double expiringTime = nextBlock;

        if (deadlineMs > 0.0 && eventsProcessed > 0 && TRUSTED_NONBLOCKING(juce::Time::getMillisecondCounterHiRes()) >= deadlineMs) {
            return false;
        }

        if (hasDeadline && scriptSafepoints >= scriptSafepointAllowance) {
            break;
        }

        if (nextNote != nullptr) {
            expiringTime = juce::jmin(expiringTime, nextNote->remainingSamples);
        }

        if (dispatcher.flagScheduler.fireNextDue(expiringTime, context)) {
            continue;
        }

        if (expiringTime >= nextBlock) {
            break;
        }

        const double expiryTime = juce::jmax(0.0, expiringTime);

        const int expirySample = static_cast<int>(std::round(expiryTime));

        const NoteScheduler::ActiveNote expiredNote = scheduler.expireNext(context.midiMessages, expirySample);

        finishExpiredNote(expiredNote, expiringTime, context);
    }

    if (context.output == NoteOutput::Heard) {
        reportDeferredEvents(nextBlock);
    }

    dispatcher.flagScheduler.advance(numSamples);

    scheduler.advance(numSamples);

    return true;
}

void EventManager::handleOrphanNotes(const DispatchContext& context)
{
    for (int i = static_cast<int>(scheduler.notes.size()) - 1; i >= 0; --i)
    {
        // Removing a note can move another note into its slot. Keep a copy so we use the removed
        // note's role to decide whether its voice should restart.
        const NoteScheduler::ActiveNote orphanedNote = scheduler.notes[static_cast<std::size_t>(i)];

        const int orphanedRunId = orphanedNote.runId;

        if (context.nodes.find(orphanedNote.nodeId) != nullptr) {
            continue;
        }

        scheduler.stopNote(i, context.midiMessages);

        if (orphanedNote.role != NoteScheduler::NoteRole::Stepping || orphanedNote.isConnectionTrigger) {
            continue;
        }

        TraversalPool::Instance* const orphanedInstance = context.traversalMap.find(orphanedRunId);

        if (orphanedInstance == nullptr) {
            continue;
        }

        TraversalLogic& traversal = orphanedInstance->logic;

        const GraphSnapshot::Node* rootNode = context.nodes.find(traversal.rootId);

        if (rootNode == nullptr) {
            context.traversalMap.erase(orphanedRunId);

            continue;
        }

        traversal.returnToRoot(context.nodes);

        writer.highlightNode(*rootNode, BridgeCommands::HighlightKind::Show, orphanedRunId, traversal.traversal.key.typeId);

        dispatcher.pushNote(*rootNode, orphanedRunId, context, 0);
    }
}

void EventManager::finishExpiredNote(const NoteScheduler::ActiveNote& expiredNote, double expiryTime, const DispatchContext& context) noexcept [[clang::nonblocking]]
{
    if (expiredNote.ornament.remainingSamples > 0.0) {
        scheduler.continueOrnament(expiredNote, context.nodes.find(expiredNote.nodeId), context, expiryTime);

        return;
    }

    if (expiredNote.role == NoteScheduler::NoteRole::ChordVoice) {
        if (NoteScheduler::isNodeAudible(expiredNote.nodeType)) {
            writer.highlightNode(expiredNote.nodeId, BridgeCommands::HighlightKind::Hide, expiredNote.runId);
        }

        return;
    }

    if (expiredNote.role == NoteScheduler::NoteRole::Voice) {
        return;
    }

    dispatcher.handleExpiredNote(expiredNote, expiryTime, context);
}

void EventManager::reportDeferredEvents(double nextBlock) noexcept [[clang::nonblocking]]
{
    const auto isDueInBlock = [nextBlock](const FlagScheduler::PendingFlag& pending) { return pending.active && pending.remainingSamples < nextBlock; };

    const NoteScheduler::ActiveNote* const deferredNote = scheduler.nextToExpire();

    const bool noteDeferred = deferredNote != nullptr && deferredNote->remainingSamples < nextBlock;
    const bool flagDeferred = std::ranges::any_of(dispatcher.flagScheduler.pendingFlags, isDueInBlock);

    if (noteDeferred || flagDeferred) {
        scheduler.budget.eventsDeferred = true;
    }
}
