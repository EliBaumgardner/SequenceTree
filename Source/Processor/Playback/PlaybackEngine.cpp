module SequenceTree.Processor;

import "JuceKit/TrustedNonblocking.h";
import "Libraries/Scripting.h";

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
        manager->scaleRemainingTimes(ratio);
    }

    traversalSession.replayRemainingSamples *= ratio;

    tempoInfo.currentSampleRate = sampleRate;
}

void PlaybackEngine::processBlock(const Snapshot* snap, juce::MidiBuffer& midiMessages, const BlockInfo& block) noexcept [[clang::nonblocking]]
{
    Restart restart = takeRestart(snap);

    const bool previewToolActive = traversalSession.previewToolActive.load();
    const bool previewToolLeft   = previewToolWasActive && !previewToolActive;

    if (block.followsHost) {
        followHostTransport(block, previewToolLeft);
    }
    else {
        isPlaying.store(standalonePlayRequested.load());
    }

    beginMidi(midiMessages);

    if (restart == Restart::NewPatch) {
        traversalSession.leavePatch(midiMessages);
    }

    const bool livePlaying = isPlaying.load() && !previewToolActive && tempoInfo.countInSamples < block.numSamples;
    const bool suspended   = wasLivePlaying && !livePlaying;
    const bool hasGraph    = snap != nullptr && snap->globalNodes != nullptr;

    const bool replayWanted    = tempoInfo.pendingRelocationSamples.has_value() || traversalSession.playback == TraversalSession::Playback::Replaying;
    const bool replayThisBlock = replayWanted && !previewToolActive;
    const bool resetHit        = restart == Restart::Reset && !replayWanted;

    ScriptProgram* activeScript = nullptr;

    if (snap != nullptr) {
        activeScript = snap->traversalScript.get();
    }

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

    reportLimits();
}

void PlaybackEngine::processBypassed(juce::MidiBuffer& midiMessages) noexcept [[clang::nonblocking]]
{
    beginMidi(midiMessages);

    traversalSession.suspendActiveNotes(midiMessages);
    traversalSession.discardPreviews(midiMessages);

    tempoInfo.expectedPpq.reset();
}

void PlaybackEngine::releaseNotes()
{
    const std::size_t soundingNotes = eventManager.scheduler.notes.size() + previewEventManager.scheduler.notes.size();
    const std::size_t noteOffBytes  = static_cast<std::size_t>(pendingNoteOffs.data.size()) + soundingNotes * NoteBudget::bytesPerNoteEvent;

    noteBudget.sampleOffset = 0;

    pendingNoteOffs.ensureSize(noteOffBytes);

    for (EventManager* manager : { &eventManager, &previewEventManager }) {
        manager->scheduler.sendNoteOffs(pendingNoteOffs);
        manager->scheduler.clear();
        manager->dispatcher.flagScheduler.clear();
    }

    traversalSession.traversals.clear();
    traversalSession.previewTraversals.clear();

    traversalSession.checkpoint.position = 0.0;

    traversalSession.playback = TraversalSession::Playback::Live;
    eventManager.writer.delivery = CommandDelivery::Deliver;

    eventManager.writer.clearAllHighlights();
    eventManager.writer.send(BridgeCommands::ArrowCommand { .kind = BridgeCommands::ArrowKind::EveryTrailReset });

    tempoInfo.expectedPpq.reset();
    tempoInfo.pendingRelocationSamples.reset();

    tempoInfo.hostPositionKnown = false;
    tempoInfo.hostWasPlaying    = false;
    tempoInfo.countInSamples    = 0;
    wasLivePlaying              = false;
}

PlaybackEngine::Restart PlaybackEngine::takeRestart(const Snapshot* snapshot) noexcept [[clang::nonblocking]]
{
    const bool resetPressed  = resetRequested.exchange(false);
    const bool patchReplaced = snapshot != nullptr && snapshot->restoreCount != playedRestoreCount;

    if (! resetPressed && ! patchReplaced) {
        return Restart::None;
    }

    traversalSession.checkpoint.position = 0.0;
    traversalSession.replaySettings      = {};

    if (traversalSession.playback == TraversalSession::Playback::Replaying) {
        tempoInfo.expectedPpq.reset();
    }

    if (! patchReplaced) {
        return Restart::Reset;
    }

    playedRestoreCount = snapshot->restoreCount;

    return Restart::NewPatch;
}

void PlaybackEngine::beginMidi(juce::MidiBuffer& midiMessages) noexcept [[clang::nonblocking]]
{
    noteBudget.sampleOffset   = 0;
    noteBudget.blockBytes     = pendingNoteOffs.data.size();
    noteBudget.notesDropped   = false;
    noteBudget.eventsDeferred = false;

    TRUSTED_NONBLOCKING(midiMessages.addEvents(pendingNoteOffs, 0, -1, 0));
    TRUSTED_NONBLOCKING(pendingNoteOffs.clear());
}

void PlaybackEngine::reportLimits() noexcept [[clang::nonblocking]]
{
    AudioUIBridge& bridge = eventManager.writer.bridge;

    if (noteBudget.notesDropped) {
        bridge.notesDropped.store(true);
        bridge.consoleNotesDropped.store(true);
    }

    if (noteBudget.eventsDeferred) {
        bridge.eventsDeferred.store(true);
        bridge.consoleEventsDeferred.store(true);
    }

    if (std::exchange(traversalSession.traversals.nodeStateRows.ranOut, false)) {
        bridge.visitCountsLost.store(true);
    }

    if (std::exchange(traversalSession.previewTraversals.nodeStateRows.ranOut, false)) {
        bridge.previewCountsLost.store(true);
    }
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

        // A manual garbage collection step can turn Luau's automatic collector back on. Stop it
        // again so the next script allocation cannot trigger cleanup while a note is due.
        TRUSTED_NONBLOCKING(lua_gc(script.state, LUA_GCSTEP, kilobytes));
        TRUSTED_NONBLOCKING(lua_gc(script.state, LUA_GCSTOP, 0));
    } while (remaining > 0 && TRUSTED_NONBLOCKING(juce::Time::getMillisecondCounterHiRes()) < deadlineMs);
}

void PlaybackEngine::followHostTransport(const BlockInfo& block, bool previewToolLeft) noexcept [[clang::nonblocking]]
{
    bool hostPlaying = false;

    const bool countedIn = std::exchange(tempoInfo.wholeBlockCountedIn, false);

    tempoInfo.countInSamples = 0;

    if (block.playHead != nullptr) {
        if (const juce::Optional<juce::AudioPlayHead::PositionInfo> position = TRUSTED_NONBLOCKING(block.playHead->getPosition())) {
            hostPlaying = position->getIsPlaying();

            const bool previewEnded = previewToolLeft && hostPlaying;
            const bool jumpForced   = previewEnded || countedIn;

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

    const double blockMinutes = block.numSamples / tempoInfo.currentSampleRate / TempoInfo::secondsPerMinute;

    // The host can change tempo midway through a block. Accept the range between the positions
    // predicted at the old and new tempos so a tempo change alone won't restart playback.
    const double steadyPpq   = tempoInfo.expectedPpq.value_or(hostPpq);
    const double newTempoPpq = steadyPpq + tempoInfo.expectedMinutes * (tempoInfo.hostBpm - tempoInfo.expectedBpm);
    const double earliestPpq = juce::jmin(steadyPpq, newTempoPpq) - TempoInfo::relocationToleranceBeats;
    const double latestPpq   = juce::jmax(steadyPpq, newTempoPpq) + TempoInfo::relocationToleranceBeats;

    const bool unexpected = ! tempoInfo.expectedPpq || hostPpq < earliestPpq || hostPpq > latestPpq;
    const bool moved      = tempoInfo.hostPositionKnown && unexpected;
    const bool jumped     = resumeNeedsReplay || moved || jumpForced;

    if (block.syncedToHost && hostPpq < 0.0) {
        const double untilStart = -hostPpq * TempoInfo::secondsPerMinute * tempoInfo.currentSampleRate / tempoInfo.hostBpm;

        tempoInfo.countInSamples      = juce::roundToInt(juce::jmin(untilStart, static_cast<double>(block.numSamples)));
        tempoInfo.wholeBlockCountedIn = tempoInfo.countInSamples == block.numSamples;
    }

    if (jumped && block.syncedToHost && tempoInfo.countInSamples < block.numSamples) {
        const double hostBeats   = juce::jmax(0.0, hostPpq);
        const double hostSeconds = hostBeats * TempoInfo::secondsPerMinute / tempoInfo.hostBpm;

        tempoInfo.pendingRelocationSamples = std::round(hostSeconds * tempoInfo.currentSampleRate);
    }

    tempoInfo.expectedPpq       = hostPpq;
    tempoInfo.expectedMinutes   = 0.0;
    tempoInfo.expectedBpm       = tempoInfo.hostBpm;
    tempoInfo.hostPositionKnown = true;

    if (hostPlaying) {
        tempoInfo.expectedPpq     = hostPpq + blockMinutes * tempoInfo.hostBpm;
        tempoInfo.expectedMinutes = blockMinutes;
    }
}

void PlaybackEngine::driveWalk(const Snapshot& snap, juce::MidiBuffer& midiMessages, const BlockInfo& block, const WalkRequest& request) noexcept
{
    const DispatchContext context = blockContext(snap, midiMessages, block);

    const DispatchContext previewContext { .nodes = context.nodes, .traversalMap = traversalSession.previewTraversals,   .midiMessages = context.midiMessages,
                                           .sampleRate = context.sampleRate, .tempoMultiplier = context.tempoMultiplier, .velocityScale = context.velocityScale,
                                           .transpose = context.transpose, .output = context.output, .graphGeneration = context.graphGeneration,
                                           .renderedOffline = context.renderedOffline };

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
        eventManager.scheduler.resumeNotes(context);

        traversalSession.playback = TraversalSession::Playback::Live;
    }

    if (request.resetHit) {
        traversalSession.restartActiveTraversals(context);
    }

    traversalSession.syncWithGraph(context);

    if (traversalSession.traversals.empty() && !traversalSession.startTraversalsFromFirstRoot(context)) {
        if (!eventManager.scheduler.notes.empty()) {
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
        .nodes           = *snap.globalNodes,
        .traversalMap    = traversalSession.traversals,
        .midiMessages    = midiMessages,
        .sampleRate      = tempoInfo.currentSampleRate,
        .tempoMultiplier = block.tempoParameter * hostTempoScale,
        .velocityScale   = block.velocityParameter / static_cast<double>(NodeInfo::maximumMidiVelocity),
        .transpose       = block.transpose,
        .output          = NoteOutput::Heard,
        .graphGeneration = snap.generation,
        .renderedOffline = block.offline
    };

    return context;
}
