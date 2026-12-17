module;

#include "Core/TrustedNonblocking.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

module SequenceTree.Processor;

import SequenceTree.Core;
import SequenceTree.Libraries;

EventManager::EventManager(AudioUIBridge& bridgeRef, NoteBudget& budget)
    : bridge   (bridgeRef),
      scheduler(budget)
{
}

void EventManager::followTempo(double tempoMultiplier) noexcept [[clang::nonblocking]]
{
    if (lastTempoMultiplier > 0.0 && tempoMultiplier != lastTempoMultiplier) {
        const double remainingScale = lastTempoMultiplier / tempoMultiplier;

        for (auto& note : scheduler.activeNotes) {
            note.remainingSamples          *= remainingScale;
            note.ornament.remainingSamples *= remainingScale;
        }

        for (auto& pending : dispatcher.flagScheduler.pendingStarts) {
            pending.remainingSamples *= remainingScale;
        }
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

    context.traversalMap.scriptSafepoints = 0;

    if (checkedGraphGeneration != context.graphGeneration) {
        handleOrphanNotes(context);

        checkedGraphGeneration = context.graphGeneration;
    }

    const bool hasDeadline = ! context.renderedOffline;

    const std::int64_t& scriptSafepoints = context.traversalMap.scriptSafepoints;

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

        if (dispatcher.flagScheduler.startNextDue(expiringTime, context)) {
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

    const auto isDueInBlock = [nextBlock](const FlagScheduler::PendingStart& pending) { return pending.active && pending.remainingSamples < nextBlock; };

    const NoteScheduler::ActiveNote* const deferredNote = scheduler.nextToExpire();

    const bool isHeard       = context.output == NoteOutput::Heard;
    const bool noteDeferred  = deferredNote != nullptr && deferredNote->remainingSamples < nextBlock;
    const bool startDeferred = std::ranges::any_of(dispatcher.flagScheduler.pendingStarts, isDueInBlock);

    if (isHeard && (noteDeferred || startDeferred)) {
        scheduler.budget.eventsDeferred = true;
    }

    dispatcher.flagScheduler.advance(numSamples);

    for (auto& note : scheduler.activeNotes) {
        note.remainingSamples -= numSamples;
    }

    return true;
}

void EventManager::handleOrphanNotes(const DispatchContext& context)
{
    auto& activeNotes = scheduler.activeNotes;

    for (int i = static_cast<int>(activeNotes.size()) - 1; i >= 0; --i)
    {
        auto& activeNote = activeNotes[i];

        const int orphanedRunId = activeNote.runId;

        const NoteScheduler::NoteRole orphanedRole = activeNote.role;

        const bool orphanedConnectionTrigger = activeNote.isConnectionTrigger;

        if (context.nodes.find(activeNote.nodeId) != nullptr) {
            continue;
        }

        scheduler.sendNoteOff(activeNote, context.midiMessages, 0);
        scheduler.removeNote(i);

        if (orphanedRole != NoteScheduler::NoteRole::Stepping || orphanedConnectionTrigger) {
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

        traversal.primary.target = traversal.rootId;
        traversal.state          = TraversalLogic::TraversalState::Active;

        traversal.childSelector.advanceAlternative(context.nodes, traversal.primary, Walk::Primary, traversal.rootId);

        bridge.highlightNode(*rootNode, BridgeCommands::HighlightKind::Show, orphanedRunId, traversal.traversal.key.typeId);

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
            bridge.highlightNode(expiredNote.nodeId, BridgeCommands::HighlightKind::Hide, expiredNote.runId);
        }

        return;
    }

    if (expiredNote.role == NoteScheduler::NoteRole::Voice) {
        return;
    }

    dispatcher.handleExpiredNote(expiredNote, expiryTime, context);
}
