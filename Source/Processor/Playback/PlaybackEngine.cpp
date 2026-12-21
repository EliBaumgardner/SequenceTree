module SequenceTree.Processor;

import "Core/TrustedNonblocking.h";
import "Libraries/JuceProcessor.h";
import "Libraries/Scripting.h";
import SequenceTree.Core;
import std;

PlaybackEngine::PlaybackEngine(AudioUIBridge& bridge)
    : eventManager       (bridge, noteBudget),
      previewEventManager(bridge, noteBudget),
      traversalSession   (eventManager, previewEventManager)
{
}

void PlaybackEngine::prepare(double sampleRate)
{
    const double ratio = sampleRate / tempoInfo.currentSampleRate;

    for (EventManager* manager : { &eventManager, &previewEventManager }) {
        for (auto& note : manager->scheduler.activeNotes) {
            note.remainingSamples          *= ratio;
            note.ornament.remainingSamples *= ratio;
        }

        for (auto& pending : manager->dispatcher.flagScheduler.pendingStarts) {
            pending.remainingSamples *= ratio;
        }
    }

    traversalSession.replayRemainingSamples *= ratio;

    tempoInfo.currentSampleRate = sampleRate;
}

void PlaybackEngine::processBlock(const Snapshot* snap, juce::MidiBuffer& midiMessages, const BlockInfo& block) noexcept [[clang::nonblocking]]
{
    bool resetHit = resetRequested.exchange(false);

    std::uint64_t resetGeneration = resetAtGeneration.load();

    const bool previewToolActive = traversalSession.previewToolActive.load();
    const bool previewToolLeft   = previewToolWasActive && !previewToolActive;

    if (snap != nullptr && resetGeneration != 0 && snap->generation >= resetGeneration && resetAtGeneration.compare_exchange_strong(resetGeneration, 0)) {
        resetHit = true;
    }

    if (resetHit) {
        traversalSession.checkpoint.position = 0.0;
        traversalSession.replaySettings      = {};
    }

    if (resetHit && traversalSession.playback == TraversalSession::Playback::Replaying) {
        tempoInfo.expectedPpq.reset();

        resetHit = false;
    }

    if (block.followsHost) {
        followHostTransport(block, previewToolLeft);
    }
    else {
        isPlaying.store(standalonePlayRequested.load());
    }

    if (resetHit && tempoInfo.pendingRelocationSamples.has_value()) {
        resetHit = false;
    }

    const bool livePlaying     = isPlaying.load() && !previewToolActive && tempoInfo.countInSamples < block.numSamples;
    const bool suspended       = wasLivePlaying && !livePlaying;
    const bool hasGraph        = snap != nullptr && snap->globalNodes != nullptr;
    const bool replayWanted    = tempoInfo.pendingRelocationSamples.has_value() || traversalSession.playback == TraversalSession::Playback::Replaying;
    const bool replayThisBlock = replayWanted && !resetHit && !previewToolActive;

    ScriptProgram* activeScript = nullptr;

    if (snap != nullptr) {
        activeScript = snap->traversalScript.get();
    }

    noteBudget.sampleOffset   = 0;
    noteBudget.blockBytes     = 0;
    noteBudget.notesDropped   = false;
    noteBudget.eventsDeferred = false;

    for (const auto& noteOff : pendingNoteOffs) {
        noteBudget.blockBytes += NoteBudget::bytesPerNoteEvent;

        TRUSTED_NONBLOCKING(midiMessages.addEvent(noteOff, 0));
    }

    TRUSTED_NONBLOCKING(pendingNoteOffs.clear());

    if (resetHit) {
        traversalSession.silenceAllNotes(midiMessages);
    }

    if (suspended) {
        traversalSession.suspendActiveNotes(midiMessages);
    }

    wasLivePlaying       = livePlaying;
    previewToolWasActive = previewToolActive;

    traversalSession.setTraversalScript(activeScript);

    if (hasGraph) {
        const WalkRequest request { .playing = livePlaying, .resetHit = resetHit, .replayThisBlock = replayThisBlock };

        driveWalk(*snap, midiMessages, block, request);
    }
    else if (resetHit) {
        traversalSession.clearTraversals();
    }

    if (activeScript != nullptr && activeScript->pool.cleanupBytes > 0) {
        cleanScriptPool(*activeScript, block);
    }

    if (noteBudget.notesDropped) {
        eventManager.bridge.notesDropped.store(true);
        eventManager.bridge.consoleNotesDropped.store(true);
    }

    if (noteBudget.eventsDeferred) {
        eventManager.bridge.eventsDeferred.store(true);
        eventManager.bridge.consoleEventsDeferred.store(true);
    }
}

void PlaybackEngine::releaseNotes()
{
    for (EventManager* manager : { &eventManager, &previewEventManager }) {
        for (const auto& note : manager->scheduler.activeNotes) {
            if (note.sent && --noteBudget.holders[note.event.midiChannel][note.event.pitch] == 0) {
                pendingNoteOffs.push_back(juce::MidiMessage::noteOff(note.event.midiChannel, note.event.pitch));
            }
        }

        manager->scheduler.clear();
        manager->dispatcher.flagScheduler.clear();
    }

    traversalSession.traversals.clear();
    traversalSession.previewTraversals.clear();

    traversalSession.checkpoint.position = 0.0;

    traversalSession.playback = TraversalSession::Playback::Live;
    eventManager.bridge.delivery = CommandDelivery::Deliver;

    tempoInfo.expectedPpq.reset();
    tempoInfo.pendingRelocationSamples.reset();

    tempoInfo.hostPositionKnown = false;
    tempoInfo.hostWasPlaying    = false;
    tempoInfo.countInSamples    = 0;
    wasLivePlaying              = false;
}

void PlaybackEngine::cleanScriptPool(ScriptProgram& script, const BlockInfo& block) const noexcept [[clang::nonblocking]]
{
    constexpr double cleanupShare = 0.05;

    constexpr std::size_t bytesPerKilobyte = 1024;
    constexpr std::size_t stepBytes        = ScriptProgram::cleanupStepKilobytes * bytesPerKilobyte;

    const double budgetMs   = cleanupShare * NodeInfo::millisecondsPerSecond * block.numSamples / tempoInfo.currentSampleRate;
    const double deadlineMs = TRUSTED_NONBLOCKING(juce::Time::getMillisecondCounterHiRes()) + budgetMs;

    auto& remaining = script.pool.cleanupBytes;

    do {
        const auto bytes = std::min(remaining, stepBytes);

        const int kilobytes = static_cast<int>((bytes + bytesPerKilobyte - 1) / bytesPerKilobyte);

        remaining -= bytes;

        TRUSTED_NONBLOCKING(lua_gc(script.state, LUA_GCSTEP, kilobytes));
        TRUSTED_NONBLOCKING(lua_gc(script.state, LUA_GCSTOP, 0));
    } while (remaining > 0 && TRUSTED_NONBLOCKING(juce::Time::getMillisecondCounterHiRes()) < deadlineMs);
}

void PlaybackEngine::followHostTransport(const BlockInfo& block, bool previewToolLeft) noexcept [[clang::nonblocking]]
{
    bool hostPlaying = false;

    const bool countingIn = tempoInfo.countInSamples > 0;

    tempoInfo.countInSamples = 0;

    if (block.playHead != nullptr) {
        if (const juce::Optional<juce::AudioPlayHead::PositionInfo> position = TRUSTED_NONBLOCKING(block.playHead->getPosition())) {
            hostPlaying = position->getIsPlaying();

            const bool previewEnded = previewToolLeft && hostPlaying;
            const bool jumpForced   = previewEnded || countingIn;

            if (const juce::Optional<double> hostBpm = position->getBpm(); hostBpm && std::isfinite(*hostBpm)) {
                tempoInfo.hostBpm = *hostBpm;
            }

            const juce::Optional<double> hostPpq = position->getPpqPosition();

            if (hostPpq && std::isfinite(*hostPpq) && tempoInfo.hostBpm > 0.0) {
                followHostPosition(block, *hostPpq, hostPlaying, jumpForced);
            }
            else {
                tempoInfo.expectedPpq.reset();
            }
        }
    }

    tempoInfo.hostWasPlaying = hostPlaying;

    if (hostPlaying != isPlaying.exchange(hostPlaying)) {
        playbackStateChanged.store(true);
    }
}

void PlaybackEngine::followHostPosition(const BlockInfo& block, double hostPpq, bool hostPlaying, bool jumpForced) noexcept [[clang::nonblocking]]
{
    const bool resumed           = hostPlaying && ! tempoInfo.hostWasPlaying;
    const bool resumeNeedsReplay = resumed && traversalSession.playback == TraversalSession::Playback::Live;
    const bool moved             = tempoInfo.hostPositionKnown && (! tempoInfo.expectedPpq || std::abs(hostPpq - *tempoInfo.expectedPpq) > TempoInfo::relocationToleranceBeats);
    const bool jumped            = resumeNeedsReplay || moved || jumpForced;

    if (block.syncedToHost && hostPpq < 0.0) {
        const double untilStart = -hostPpq * TempoInfo::secondsPerMinute * tempoInfo.currentSampleRate / tempoInfo.hostBpm;

        tempoInfo.countInSamples = juce::roundToInt(juce::jmin(untilStart, static_cast<double>(block.numSamples)));
    }

    if (jumped && block.syncedToHost && tempoInfo.countInSamples < block.numSamples) {
        const double hostBeats   = juce::jmax(0.0, hostPpq);
        const double hostSeconds = hostBeats * TempoInfo::secondsPerMinute / tempoInfo.hostBpm;

        tempoInfo.pendingRelocationSamples = std::round(hostSeconds * tempoInfo.currentSampleRate);
    }

    tempoInfo.expectedPpq       = hostPpq;
    tempoInfo.hostPositionKnown = true;

    if (hostPlaying) {
        tempoInfo.expectedPpq = hostPpq + block.numSamples / tempoInfo.currentSampleRate * tempoInfo.hostBpm / TempoInfo::secondsPerMinute;
    }
}

void PlaybackEngine::driveWalk(const Snapshot& snap, juce::MidiBuffer& midiMessages, const BlockInfo& block, const WalkRequest& request) noexcept
{
    const DispatchContext context = blockContext(snap, midiMessages, block);

    const DispatchContext previewContext { context.nodes, traversalSession.previewTraversals, context.midiMessages,
                                           context.sampleRate, context.tempoMultiplier,
                                           context.velocityScale, context.transpose, context.output, context.graphGeneration,
                                           context.renderedOffline };

    traversalSession.playPreview(previewContext, block.numSamples);

    if (!request.playing && !request.replayThisBlock) {
        if (request.resetHit) {
            traversalSession.clearTraversals();
        }

        return;
    }

    noteBudget.sampleOffset = tempoInfo.countInSamples;

    eventManager.followTempo(context.tempoMultiplier);

    if (tempoInfo.pendingRelocationSamples) {
        traversalSession.beginReplay(context, *tempoInfo.pendingRelocationSamples, request.playing);

        tempoInfo.pendingRelocationSamples.reset();
    }

    traversalSession.renderingOffline = block.offline;

    const bool catchingUp = traversalSession.playback == TraversalSession::Playback::Replaying && traversalSession.requestedPosition >= 1.0;

    if (traversalSession.continueReplay(context, block.numSamples, request.playing) == TraversalSession::Playback::Replaying) {
        return;
    }

    if (!request.playing) {
        return;
    }

    if (catchingUp || traversalSession.playback == TraversalSession::Playback::Suspended || traversalSession.playback == TraversalSession::Playback::Cued) {
        traversalSession.resumeSuspendedNotes(context);
    }

    if (request.resetHit) {
        traversalSession.restartActiveTraversals(context);
    }

    traversalSession.syncWithGraph(context);

    if (traversalSession.traversals.empty() && !traversalSession.startTraversalsFromFirstRoot(context)) {
        if (!eventManager.scheduler.activeNotes.empty()) {
            traversalSession.silenceAllNotes(midiMessages);
        }

        return;
    }

    const int playingSamples = block.numSamples - tempoInfo.countInSamples;

    eventManager.processEvents(playingSamples, context);
}

DispatchContext PlaybackEngine::blockContext(const Snapshot& snap, juce::MidiBuffer& midiMessages, const BlockInfo& block) noexcept
{
    double hostTempoScale = 1.0;

    if (tempoInfo.hostBpm > 0.0) {
        hostTempoScale = tempoInfo.hostBpm / TempoInfo::referenceBpm;
    }

    const DispatchContext context {
        *snap.globalNodes,
        traversalSession.traversals,
        midiMessages,
        tempoInfo.currentSampleRate,
        block.tempoParameter * hostTempoScale,
        block.velocityParameter / static_cast<double>(NodeInfo::maximumMidiVelocity),
        block.transpose,
        NoteOutput::Heard,
        snap.generation,
        block.offline
    };

    return context;
}
