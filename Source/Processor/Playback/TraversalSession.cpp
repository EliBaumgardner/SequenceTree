module SequenceTree.Processor;

import "JuceKit/TrustedNonblocking.h";

TraversalSession::TraversalSession(EventManager& eventManager, EventManager& previewEventManager)
    : traversals         (maxConcurrentTraversals, NodeRowSlab::playbackRowCapacity),
      previewTraversals  (maxPreviewTraversals,    NodeRowSlab::previewRowCapacity, maxConcurrentTraversals),
      eventManager       (eventManager),
      previewEventManager(previewEventManager)
{
    traversals.reportHost          = &eventManager.dispatcher.stepper.reports;
    previewTraversals.reportHost   = &previewEventManager.dispatcher.stepper.reports;
    previewTraversals.mode         = TraversalMode::Preview;
    previewTraversals.runIdCounter = previewRunIdBase;

    replayMidi.ensureSize(replayMidiCapacityBytes);
}

void TraversalSession::clearTraversals() noexcept [[clang::nonblocking]]
{
    eventManager.dispatcher.flagScheduler.clear();

    eventManager.writer.send(BridgeCommands::ArrowCommand { .kind = BridgeCommands::ArrowKind::EveryTrailReset });

    traversals.clear();
}

void TraversalSession::setTraversalScript(ScriptProgram* script) noexcept [[clang::nonblocking]]
{
    traversals.script        = script;
    previewTraversals.script = script;

    for (auto& [runId, instance] : traversals.entries()) {
        instance.logic.script = script;
    }

    for (auto& [runId, instance] : previewTraversals.entries()) {
        instance.logic.script = script;
    }
}

void TraversalSession::silenceAllNotes(juce::MidiBuffer& midiMessages) noexcept [[clang::nonblocking]]
{
    eventManager.scheduler.sendNoteOffs(midiMessages);

    eventManager.writer.clearAllHighlights();
    eventManager.writer.send(BridgeCommands::ArrowCommand { .kind = BridgeCommands::ArrowKind::EveryTrailReset });

    eventManager.scheduler.clear();

    if (playback == Playback::Suspended || playback == Playback::Cued) {
        playback = Playback::Live;
    }
}

void TraversalSession::discardPreviews(juce::MidiBuffer& midiMessages) noexcept [[clang::nonblocking]]
{
    const auto discardRequest = [](const EditorCommands::Preview&) noexcept [[clang::nonblocking]] {};

    previewStopOwed.store(false);

    stopPreview(midiMessages);

    TRUSTED_NONBLOCKING(previewRequests.drain(discardRequest));
}

void TraversalSession::leavePatch(juce::MidiBuffer& midiMessages) noexcept [[clang::nonblocking]]
{
    eventManager.writer.delivery = CommandDelivery::Deliver;

    discardPreviews(midiMessages);
    silenceAllNotes(midiMessages);

    clearTraversals();

    playback               = Playback::Live;
    replayRemainingSamples = 0.0;
}

void TraversalSession::suspendActiveNotes(juce::MidiBuffer& midiMessages) noexcept [[clang::nonblocking]]
{
    if (playback != Playback::Live) {
        return;
    }

    eventManager.scheduler.sendNoteOffs(midiMessages);

    playback = Playback::Suspended;
}

void TraversalSession::restartActiveTraversals(const DispatchContext& context) noexcept [[clang::nonblocking]]
{
    restartRootScratch.clear();
    eventManager.dispatcher.flagScheduler.clear();

    for (const auto& [runId, instance] : traversals.entries()) {
        if (instance.runtime.isSpawned()) {
            continue;
        }

        const NodeInfo::Id rootId = homeRootId(instance);

        const bool isListed = std::ranges::find(restartRootScratch, rootId) != restartRootScratch.end();

        if (! isListed && ! restartRootScratch.push(rootId)) {
            break;
        }
    }

    eventManager.writer.send(BridgeCommands::ArrowCommand { .kind = BridgeCommands::ArrowKind::EveryTrailReset });

    traversals.clear();

    for (NodeInfo::Id rootId : restartRootScratch) {
        const GraphSnapshot::Node* rootNode = context.nodes.find(rootId);

        if (rootNode == nullptr) {
            continue;
        }

        for (const TraversalInfo::Settings& assigned : rootNode->traversals) {
            eventManager.dispatcher.startRun({ .startNode = *rootNode, .traversal = assigned }, context);
        }
    }
}

void TraversalSession::syncWithGraph(const DispatchContext& context) noexcept [[clang::nonblocking]]
{
    if (context.graphGeneration == syncedGraphGeneration && traversals.epoch == syncedPoolEpoch) {
        return;
    }

    syncActiveTraversals(context.nodes);

    removeDeletedTraversals(context.nodes, context.midiMessages);

    if (context.graphGeneration != syncedGraphGeneration) {
        startMissingTraversals(context);
    }

    syncTraversalLoopLimits(context);

    syncedGraphGeneration = context.graphGeneration;
    syncedPoolEpoch       = traversals.epoch;
}

void TraversalSession::playPreview(const DispatchContext& context, int numSamples) noexcept [[clang::nonblocking]]
{
    const auto takeRequest = [this](const EditorCommands::Preview& request) noexcept [[clang::nonblocking]] { return takenPreviewRequests.push(request); };

    previewEventManager.dispatcher.seedVisitsLeft = numSamples * seedVisitsPerSample;

    if (previewStopOwed.load()) {
        discardPreviews(context.midiMessages);
    }

    takenPreviewRequests.clear();

    TRUSTED_NONBLOCKING(previewRequests.drain(takeRequest));

    for (const EditorCommands::Preview& request : takenPreviewRequests) {
        applyPreviewRequest(request, context);
    }

    previewEventManager.dispatcher.startSeededRuns(context);

    previewEventManager.followTempo(context.tempoMultiplier);

    if (! previewTraversals.empty()) {
        previewEventManager.processEvents(numSamples, context);
    }
}

void TraversalSession::beginReplay(const DispatchContext& context, double targetSamples, bool playing) noexcept [[clang::nonblocking]]
{
    const bool heardAtOnce      = targetSamples < 1.0;
    const bool startsWhenPlayed = heardAtOnce && !playing;

    NoteOutput replayOutput = NoteOutput::Discarded;

    if (heardAtOnce) {
        replayOutput = NoteOutput::Heard;
    }

    silenceAllNotes(context.midiMessages);

    clearTraversals();

    eventManager.writer.beginRecording();

    if (startsWhenPlayed) {
        eventManager.writer.deliverRecording();

        playback = Playback::Live;

        return;
    }

    playback               = Playback::Replaying;
    replayRemainingSamples = targetSamples;
    requestedPosition      = targetSamples;
    replayPosition         = 0.0;

    TRUSTED_NONBLOCKING(replayMidi.clear());

    if (restoreCheckpoint(context, targetSamples)) {
        return;
    }

    startReplayFromRoot(context, replayOutput);
}

bool TraversalSession::startTraversalsFromFirstRoot(const DispatchContext& context) noexcept [[clang::nonblocking]]
{
    const std::optional<NodeInfo::Id> rootId = context.nodes.startRootId;

    const GraphSnapshot::Node* const rootNode = context.nodes.find(rootId);

    if (rootNode == nullptr) {
        return false;
    }

    for (const TraversalInfo::Settings& assigned : rootNode->traversals) {
        eventManager.dispatcher.startRun({ .startNode = *rootNode, .traversal = assigned }, context);
    }

    return true;
}

TraversalSession::Playback TraversalSession::continueReplay(const DispatchContext& context, int numSamples, bool playing) noexcept [[clang::nonblocking]]
{
    const bool heardAtOnce = playing && replayRemainingSamples < 1.0 && replayPosition == 0.0;

    const int heardBlockBytes = eventManager.scheduler.budget.blockBytes;

    NoteOutput replayOutput = NoteOutput::Discarded;

    if (heardAtOnce) {
        replayOutput = NoteOutput::Heard;
    }

    if (playback != Playback::Replaying) {
        return playback;
    }

    const DispatchContext replayContext { .nodes = context.nodes, .traversalMap = context.traversalMap, .midiMessages = replayMidi,
                                          .sampleRate = context.sampleRate, .tempoMultiplier = context.tempoMultiplier, .velocityScale = context.velocityScale,
                                          .transpose = context.transpose, .output = replayOutput, .graphGeneration = context.graphGeneration,
                                          .renderedOffline = context.renderedOffline };

    syncWithGraph(replayContext);

    processReplayChunks(replayContext, numSamples, heardBlockBytes);

    if (replayRemainingSamples >= 1.0) {
        if (playing) {
            replayRemainingSamples += numSamples;
        }

        return Playback::Replaying;
    }

    finishReplay(context, playing);

    return playback;
}

void TraversalSession::syncActiveTraversals(const GraphSnapshot::NodeMap& nodes) noexcept [[clang::nonblocking]]
{
    for (auto& [runId, instance] : traversals.entries()) {
        TraversalLogic& logic = instance.logic;

        if (instance.runtime.asFlag) {
            const GraphSnapshot::Node* flagNode = nodes.find(instance.runtime.sourceNodeId);

            if (flagNode != nullptr && flagNode->flag.traversal.key == logic.traversal.key) {
                logic.traversal = flagNode->flag.traversal;
            }

            continue;
        }

        const GraphSnapshot::Node* rootNode = nodes.find(homeRootId(instance));

        if (rootNode == nullptr) {
            continue;
        }

        for (const TraversalInfo::Settings& assigned : rootNode->traversals) {
            if (assigned.key == logic.traversal.key) {
                logic.traversal = assigned;

                break;
            }
        }
    }
}

void TraversalSession::removeDeletedTraversals(const GraphSnapshot::NodeMap& nodes, juce::MidiBuffer& midiMessages) noexcept [[clang::nonblocking]]
{
    removedRunIdScratch.clear();

    for (const auto& [runId, instance] : traversals.entries()) {
        const TraversalLogic& traverser = instance.logic;

        bool stillAssigned = false;

        const GraphSnapshot::Node* rootNode = nodes.find(homeRootId(instance));

        if (rootNode != nullptr) {
            if (instance.runtime.asFlag) {
                stillAssigned = true;
            }
            else {
                for (const TraversalInfo::Settings& assigned : rootNode->traversals) {
                    if (assigned.key == traverser.traversal.key) {
                        stillAssigned = true;

                        break;
                    }
                }
            }
        }

        if (! stillAssigned && ! removedRunIdScratch.push(runId)) {
            break;
        }
    }

    for (int runId : removedRunIdScratch) {
        stopTraversalNotes(runId, midiMessages);

        traversals.erase(runId);
    }
}

void TraversalSession::startMissingTraversals(const DispatchContext& context) noexcept [[clang::nonblocking]]
{
    activeRootIdScratch.clear();

    for (const auto& [runId, instance] : traversals.entries()) {
        if (instance.runtime.isSpawned()) {
            continue;
        }

        const NodeInfo::Id rootId = homeRootId(instance);

        const bool isListed = std::ranges::find(activeRootIdScratch, rootId) != activeRootIdScratch.end();

        if (! isListed && ! activeRootIdScratch.push(rootId)) {
            break;
        }
    }

    auto isActive = [this](NodeInfo::Id rootId, const TraversalInfo::Key& key) noexcept [[clang::nonblocking]] {
        for (const auto& [runId, instance] : traversals.entries()) {
            if (homeRootId(instance) == rootId && instance.logic.traversal.key == key) {
                return true;
            }
        }

        return false;
    };

    for (NodeInfo::Id rootId : activeRootIdScratch) {
        const GraphSnapshot::Node* rootNode = context.nodes.find(rootId);

        if (rootNode == nullptr) {
            continue;
        }

        for (const TraversalInfo::Settings& assigned : rootNode->traversals) {
            if (isActive(rootId, assigned.key)) {
                continue;
            }

            eventManager.dispatcher.startRun({ .startNode = *rootNode, .traversal = assigned }, context);
        }
    }
}

void TraversalSession::syncTraversalLoopLimits(const DispatchContext& context) noexcept [[clang::nonblocking]]
{
    for (auto& [runId, instance] : traversals.entries())
    {
        TraversalLogic& traversal = instance.logic;

        const GraphSnapshot::Node* const rootNode = context.nodes.find(traversal.rootId);

        if (rootNode == nullptr || instance.runtime.stopRequested) {
            continue;
        }

        if (traversal.followLoopLimit(context.nodes, rootNode->graphLoopLimit)) {
            eventManager.writer.highlightNode(*rootNode, BridgeCommands::HighlightKind::Show, runId, traversal.traversal.key.typeId);

            eventManager.dispatcher.pushNote(*rootNode, runId, context, 0);
        }
    }
}

void TraversalSession::stopTraversalNotes(int runId, juce::MidiBuffer& midiMessages) noexcept [[clang::nonblocking]]
{
    NoteScheduler& scheduler = eventManager.scheduler;

    for (int i = static_cast<int>(scheduler.notes.size()) - 1; i >= 0; --i) {
        const NoteScheduler::ActiveNote& note = scheduler.notes[static_cast<std::size_t>(i)];

        const NodeInfo::Id stoppedNodeId = note.nodeId;

        if (note.runId != runId || note.role == NoteScheduler::NoteRole::ChordVoice) {
            continue;
        }

        scheduler.stopNote(i, midiMessages);

        eventManager.writer.highlightNode(stoppedNodeId, BridgeCommands::HighlightKind::Hide, runId);
    }

    eventManager.writer.pushArrowReset(BridgeCommands::primaryTrail(runId));
    eventManager.writer.pushArrowReset(BridgeCommands::modulatorTrail(runId));
}

void TraversalSession::applyPreviewRequest(const EditorCommands::Preview& request, const DispatchContext& context) noexcept [[clang::nonblocking]]
{
    switch (request.kind) {
        case EditorCommands::Preview::Kind::Start: {
            stopPreview(context.midiMessages);
            startPreview(request, context);
            break;
        }
        case EditorCommands::Preview::Kind::Stop: {
            stopPreview(context.midiMessages);
            break;
        }
        case EditorCommands::Preview::Kind::SetRepeat: {
            break;
        }
    }

    for (auto& [runId, instance] : previewTraversals.entries()) {
        instance.logic.repeatPreview(request.repeat);
    }
}

void TraversalSession::startPreview(const EditorCommands::Preview& request, const DispatchContext& context) noexcept [[clang::nonblocking]]
{
    const GraphSnapshot::Node* const clickedNode = context.nodes.find(request.nodeId);

    const GraphSnapshot::Node* hostNode = clickedNode;
    const GraphSnapshot::Node* rootNode = nullptr;

    TraversalInfo::Settings traversal = request.traversal;

    std::optional<NodeInfo::Id> alternativeId;

    if (clickedNode == nullptr) {
        return;
    }

    if (clickedNode->nodeType == NodeInfo::Kind::Alternative) {
        alternativeId = clickedNode->nodeID;
        hostNode      = context.nodes.find(clickedNode->parentId);
    }
    else if (clickedNode->nodeType != NodeInfo::Kind::Node && clickedNode->nodeType != NodeInfo::Kind::Root) {
        return;
    }

    if (hostNode == nullptr) {
        return;
    }

    rootNode = context.nodes.find(hostNode->graphID);

    if (rootNode != nullptr) {
        for (const TraversalInfo::Settings& equipped : rootNode->traversals) {
            if (equipped.key.typeId == traversal.key.typeId) {
                traversal = equipped;

                break;
            }
        }
    }

    previewTraversals.previewVisitCount = juce::jmax(1, request.visitCount);

    const int runId = previewTraversals.nextRunId();

    TraversalPool::Instance* const instance = previewTraversals.acquire(runId, hostNode->graphID, traversal);

    if (instance == nullptr) {
        previewEventManager.writer.bridge.traversalsDropped.store(true);

        return;
    }

    instance->logic.childSelector.random.separateRun(runId);

    instance->logic.beginPreview(context.nodes, hostNode->nodeID, alternativeId);

    previewEventManager.writer.highlightNode(*clickedNode, BridgeCommands::HighlightKind::Show, runId, traversal.key.typeId);

    if (! instance->logic.seeding.has_value()) {
        previewEventManager.dispatcher.pushNote(*hostNode, runId, context, 0);
    }
}

void TraversalSession::stopPreview(juce::MidiBuffer& midiMessages) noexcept [[clang::nonblocking]]
{
    BridgeWriter& writer = previewEventManager.writer;

    auto hideTarget = [&writer](std::optional<NodeInfo::Id> target, int runId) noexcept [[clang::nonblocking]] {
        if (target.has_value()) {
            writer.highlightNode(*target, BridgeCommands::HighlightKind::Hide, runId);
        }
    };

    previewEventManager.scheduler.sendNoteOffs(midiMessages);

    for (const NoteScheduler::ActiveNote& note : previewEventManager.scheduler.notes) {
        writer.highlightNode(note.nodeId, BridgeCommands::HighlightKind::Hide, note.runId);
    }

    for (const auto& [runId, instance] : previewTraversals.entries()) {
        hideTarget(instance.logic.primary.target,               runId);
        hideTarget(instance.logic.primary.alternativeTarget,    runId);
        hideTarget(instance.logic.mod.walker.target,            runId);
        hideTarget(instance.logic.mod.walker.alternativeTarget, runId);

        writer.pushArrowReset(BridgeCommands::primaryTrail(runId));
        writer.pushArrowReset(BridgeCommands::modulatorTrail(runId));
    }

    previewEventManager.scheduler.clear();
    previewEventManager.dispatcher.flagScheduler.clear();
    previewTraversals.clear();
}

void TraversalSession::startReplayFromRoot(const DispatchContext& context, NoteOutput replayOutput) noexcept [[clang::nonblocking]]
{
    const DispatchContext replayContext { .nodes = context.nodes, .traversalMap = context.traversalMap, .midiMessages = replayMidi,
                                          .sampleRate = context.sampleRate, .tempoMultiplier = context.tempoMultiplier, .velocityScale = context.velocityScale,
                                          .transpose = context.transpose, .output = replayOutput, .graphGeneration = context.graphGeneration,
                                          .renderedOffline = context.renderedOffline };

    const int heardBlockBytes = eventManager.scheduler.budget.blockBytes;

    startTraversalsFromFirstRoot(replayContext);

    if (replayOutput == NoteOutput::Discarded) {
        eventManager.scheduler.budget.blockBytes = heardBlockBytes;
    }
}

void TraversalSession::processReplayChunks(const DispatchContext& replayContext, int numSamples, int heardBlockBytes) noexcept [[clang::nonblocking]]
{
    const double sampleRate = replayContext.sampleRate;

    const double budgetMs  = NodeInfo::millisecondsPerSecond * replayShareOfBlock * numSamples / sampleRate;
    const double startedMs = TRUSTED_NONBLOCKING(juce::Time::getMillisecondCounterHiRes());

    double deadlineMs = 0.0;

    if (! renderingOffline) {
        deadlineMs = startedMs + budgetMs;
    }

    while (replayRemainingSamples >= 1.0) {
        const double untilTarget = requestedPosition - replayPosition;

        double distance = replayRemainingSamples;

        // The host keeps moving while playback catches up. Save the voices at the original jump
        // destination so the next loop can start there without retracing the song.
        if (untilTarget >= 1.0 && untilTarget < distance) {
            distance = untilTarget;
        }

        const int chunkSamples = static_cast<int>(juce::jmin(distance, replayChunkSamples));

        const bool completed = eventManager.processEvents(chunkSamples, replayContext, deadlineMs);

        TRUSTED_NONBLOCKING(replayMidi.clear());

        eventManager.scheduler.budget.blockBytes = heardBlockBytes;

        if (! completed) {
            break;
        }

        replayRemainingSamples               -= chunkSamples;
        replayPosition                       += chunkSamples;
        eventManager.writer.recording.clockMs += NodeInfo::millisecondsPerSecond * chunkSamples / sampleRate;

        if (replayPosition == requestedPosition) {
            saveCheckpoint(replayContext);
        }

        if (! renderingOffline && TRUSTED_NONBLOCKING(juce::Time::getMillisecondCounterHiRes()) >= deadlineMs) {
            break;
        }
    }
}

void TraversalSession::finishReplay(const DispatchContext& context, bool playing) noexcept [[clang::nonblocking]]
{
    eventManager.writer.deliverRecording();

    for (const auto& [runId, instance] : traversals.entries()) {
        eventManager.writer.pushTrace({ BridgeCommands::ConsoleKind::RunStarted, ScriptPrintKind::Line, 0, runId, instance.logic.traversal.key.typeId, instance.logic.primary.target, 0 });
    }

    if (playing) {
        TRUSTED_NONBLOCKING(context.midiMessages.addEvents(replayMidi, 0, -1, 0));
    }

    TRUSTED_NONBLOCKING(replayMidi.clear());

    playback = Playback::Cued;

    if (playing) {
        playback = Playback::Live;
    }
}

void TraversalSession::saveCheckpoint(const DispatchContext& context) noexcept [[clang::nonblocking]]
{
    const bool sameTiming = replaySettings.tempoMultiplier == context.tempoMultiplier && replaySettings.sampleRate == context.sampleRate;
    const bool sameSound  = replaySettings.velocityScale == context.velocityScale && replaySettings.transpose == context.transpose;
    const bool sameGraph  = context.graphGeneration == replaySettings.graphGeneration;

    const bool canSave = sameTiming && sameSound && sameGraph && previewTraversals.empty();

    if (!canSave || (traversals.script != nullptr && !traversals.script->checkpointTables(ScriptProgram::CheckpointAction::Save, maxConcurrentTraversals))) {
        checkpoint.position = 0.0;

        return;
    }

    checkpoint.walks.restoreFrom(traversals);

    checkpoint.notes.clear();

    for (const NoteScheduler::ActiveNote& note : eventManager.scheduler.notes) {
        if (! checkpoint.notes.push(note)) {
            break;
        }
    }

    checkpoint.flags     = eventManager.dispatcher.flagScheduler.pendingFlags;
    checkpoint.recording = eventManager.writer.recording;
    checkpoint.settings  = replaySettings;
    checkpoint.position  = replayPosition;
}

bool TraversalSession::restoreCheckpoint(const DispatchContext& context, double targetSamples) noexcept [[clang::nonblocking]]
{
    replaySettings = { context.sampleRate, context.tempoMultiplier, context.velocityScale, context.transpose, context.graphGeneration };

    if (traversals.script != nullptr) {
        replaySettings.scriptGeneration = traversals.script->generation;
    }

    if (checkpoint.position < 1.0 || checkpoint.position > targetSamples || checkpoint.settings != replaySettings || !previewTraversals.empty()) {
        return false;
    }

    if (traversals.script != nullptr && !traversals.script->checkpointTables(ScriptProgram::CheckpointAction::Restore, maxConcurrentTraversals)) {
        return false;
    }

    traversals.restoreFrom(checkpoint.walks);

    for (const NoteScheduler::ActiveNote& note : checkpoint.notes) {
        eventManager.scheduler.restoreNote(note);
    }

    eventManager.dispatcher.flagScheduler.pendingFlags = checkpoint.flags;
    eventManager.writer.recording                      = checkpoint.recording;
    replayPosition                                     = checkpoint.position;
    replayRemainingSamples                            -= checkpoint.position;

    return true;
}

NodeInfo::Id TraversalSession::homeRootId(const TraversalPool::Instance& instance) noexcept [[clang::nonblocking]]
{
    if (instance.runtime.originRootId.has_value()) {
        return *instance.runtime.originRootId;
    }

    return instance.logic.rootId;
}
