module;

#include "Core/TrustedNonblocking.h"

module SequenceTree.Processor;

import "Libraries/JuceProcessor.h";
import SequenceTree.Core;
import std;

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

    eventManager.bridge.send(BridgeCommands::ArrowCommand { .kind = BridgeCommands::ArrowKind::EveryTrailReset });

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
    for (auto& note : eventManager.scheduler.activeNotes) {
        eventManager.scheduler.sendNoteOff(note, midiMessages, 0);
    }

    eventManager.bridge.clearAllHighlights();
    eventManager.bridge.send(BridgeCommands::ArrowCommand { .kind = BridgeCommands::ArrowKind::EveryTrailReset });

    eventManager.scheduler.clear();

    if (playback == Playback::Suspended || playback == Playback::Cued) {
        playback = Playback::Live;
    }
}

void TraversalSession::suspendActiveNotes(juce::MidiBuffer& midiMessages) noexcept [[clang::nonblocking]]
{
    if (playback != Playback::Live) {
        return;
    }

    for (auto& note : eventManager.scheduler.activeNotes) {
        eventManager.scheduler.sendNoteOff(note, midiMessages, 0);
    }

    playback = Playback::Suspended;
}

void TraversalSession::resumeSuspendedNotes(const DispatchContext& context) noexcept [[clang::nonblocking]]
{
    NoteScheduler& scheduler = eventManager.scheduler;

    for (auto& note : scheduler.activeNotes) {
        if (context.nodes.find(note.nodeId) != nullptr) {
            if (std::round(note.remainingSamples) > 0.0) {
                scheduler.sendNoteOn(note, context, 0);
            }

            continue;
        }

        if (NoteScheduler::isNoteSounding(note)) {
            --scheduler.budget.soundingNotes;
        }

        note.sound = NoteScheduler::Sound::Silent;
    }

    playback = Playback::Live;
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

        if (std::ranges::find(restartRootScratch, rootId) == restartRootScratch.end()) {
            restartRootScratch.push(rootId);
        }
    }

    eventManager.bridge.send(BridgeCommands::ArrowCommand { .kind = BridgeCommands::ArrowKind::EveryTrailReset });

    traversals.clear();

    for (NodeInfo::Id rootId : restartRootScratch) {
        const GraphSnapshot::Node* rootNode = context.nodes.find(rootId);

        if (rootNode == nullptr) {
            continue;
        }

        for (const TraversalInfo::Settings& assigned : rootNode->traversals) {
            startTraversal(*rootNode, assigned, context);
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
    AudioUIBridge& bridge = previewEventManager.bridge;

    const CommandDelivery replayDelivery = bridge.delivery;

    const auto applyRequest = [this, &context](const EditorCommands::Preview& request) noexcept [[clang::nonblocking]] {
        int loopLimit = 1;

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

        if (request.repeat) {
            loopLimit = 0;
        }

        for (auto& [runId, instance] : previewTraversals.entries()) {
            if (instance.logic.loop.returnId.has_value()) {
                instance.logic.loop.limit = loopLimit;
            }
        }
    };

    bridge.delivery = CommandDelivery::Deliver;

    TRUSTED_NONBLOCKING(previewRequests.drain(applyRequest));

    previewEventManager.followTempo(context.tempoMultiplier);

    if (! previewTraversals.empty()) {
        previewEventManager.processEvents(numSamples, context);
    }

    bridge.delivery = replayDelivery;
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

    eventManager.bridge.beginRecording();

    if (startsWhenPlayed) {
        eventManager.bridge.deliverRecording();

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

    for (const TraversalInfo::Settings& traversal : rootNode->traversals) {
        startTraversal(*rootNode, traversal, context);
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

    const DispatchContext replayContext { context.nodes, context.traversalMap, replayMidi,
                                          context.sampleRate, context.tempoMultiplier,
                                          context.velocityScale, context.transpose, replayOutput, context.graphGeneration,
                                          context.renderedOffline };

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

        if (!stillAssigned) {
            removedRunIdScratch.push(runId);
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

        if (std::ranges::find(activeRootIdScratch, rootId) == activeRootIdScratch.end()) {
            activeRootIdScratch.push(rootId);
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

            startTraversal(*rootNode, assigned, context);
        }
    }
}

void TraversalSession::syncTraversalLoopLimits(const DispatchContext& context) noexcept [[clang::nonblocking]]
{
    for (auto& [runId, instance] : traversals.entries())
    {
        TraversalLogic& traversal = instance.logic;

        const GraphSnapshot::Node* rootEntry = context.nodes.find(traversal.rootId);

        if (rootEntry == nullptr) {
            continue;
        }

        const GraphSnapshot::Node& rootNode = *rootEntry;

        int newLoopLimit = rootNode.graphLoopLimit;

        if (newLoopLimit == traversal.loop.limit) {
            continue;
        }

        traversal.loop.limit = newLoopLimit;

        if (traversal.state == TraversalLogic::TraversalState::End) {
            if (newLoopLimit == 0 || traversal.loop.count < newLoopLimit) {
                traversal.primary.target = traversal.rootId;
                traversal.state          = TraversalLogic::TraversalState::Active;

                traversal.childSelector.advanceAlternative(context.nodes, traversal.primary, Walk::Primary, traversal.rootId);

                eventManager.bridge.highlightNode(rootNode, BridgeCommands::HighlightKind::Show, runId, traversal.traversal.key.typeId);

                eventManager.dispatcher.pushNote(rootNode, runId, context, 0);
            }
        }
    }
}

void TraversalSession::startTraversal(const GraphSnapshot::Node& rootNode, const TraversalInfo::Settings& traversal,
                                      const DispatchContext& context)
{
    const NodeInfo::Id rootId = rootNode.nodeID;

    const int runId = traversals.nextRunId();

    TraversalPool::Instance* acquired = traversals.acquire(runId, rootId, traversal);

    if (acquired == nullptr) {
        eventManager.bridge.traversalsDropped.store(true);

        return;
    }

    acquired->logic.begin(context.nodes, rootId, rootNode.graphLoopLimit);

    eventManager.bridge.pushTrace({ BridgeCommands::ConsoleKind::RunStarted, ScriptPrintKind::Line, 0, runId, traversal.key.typeId, rootId, 0 });

    eventManager.bridge.highlightNode(rootNode, BridgeCommands::HighlightKind::Show, runId, traversal.key.typeId);

    eventManager.dispatcher.pushNote(rootNode, runId, context, 0);
}

void TraversalSession::stopTraversalNotes(int runId, juce::MidiBuffer& midiMessages)
{
    auto& activeNotes = eventManager.scheduler.activeNotes;

    for (int i = static_cast<int>(activeNotes.size()) - 1; i >= 0; --i) {
        auto& note = activeNotes[i];

        const NodeInfo::Id stoppedNodeId = note.nodeId;

        if (note.runId != runId || note.role == NoteScheduler::NoteRole::ChordVoice) {
            continue;
        }

        eventManager.scheduler.sendNoteOff(note, midiMessages, 0);

        eventManager.scheduler.removeNote(i);

        eventManager.bridge.highlightNode(stoppedNodeId, BridgeCommands::HighlightKind::Hide, runId);
    }

    eventManager.bridge.pushArrowReset(BridgeCommands::primaryTrail(runId));
    eventManager.bridge.pushArrowReset(BridgeCommands::modulatorTrail(runId));
}

void TraversalSession::startPreview(const EditorCommands::Preview& request, const DispatchContext& context)
{
    const GraphSnapshot::Node* const clickedNode   = context.nodes.find(request.nodeId);
    const GraphSnapshot::Node*       hostNode      = clickedNode;
    const GraphSnapshot::Node*       rootNode      = nullptr;

    TraversalInfo::Settings         traversal     = request.traversal;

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
        previewEventManager.bridge.traversalsDropped.store(true);

        return;
    }

    instance->logic.childSelector.selectionRandom = (instance->logic.childSelector.selectionRandom ^ static_cast<unsigned int>(runId) * TraversalLogic::seedInstanceMultiplier) | 1u;

    instance->logic.beginPreview(context.nodes, hostNode->nodeID, alternativeId);

    previewEventManager.bridge.highlightNode(*clickedNode, BridgeCommands::HighlightKind::Show, runId, traversal.key.typeId);

    previewEventManager.dispatcher.pushNote(*hostNode, runId, context, 0);
}

void TraversalSession::stopPreview(juce::MidiBuffer& midiMessages) noexcept [[clang::nonblocking]]
{
    AudioUIBridge& bridge = previewEventManager.bridge;

    auto hideTarget = [&bridge](std::optional<NodeInfo::Id> target, int runId) noexcept [[clang::nonblocking]] {
        if (target.has_value()) {
            bridge.highlightNode(*target, BridgeCommands::HighlightKind::Hide, runId);
        }
    };

    for (auto& note : previewEventManager.scheduler.activeNotes) {
        previewEventManager.scheduler.sendNoteOff(note, midiMessages, 0);

        bridge.highlightNode(note.nodeId, BridgeCommands::HighlightKind::Hide, note.runId);
    }

    for (const auto& [runId, instance] : previewTraversals.entries()) {
        hideTarget(instance.logic.primary.target,               runId);
        hideTarget(instance.logic.primary.alternativeTarget,    runId);
        hideTarget(instance.logic.mod.walker.target,            runId);
        hideTarget(instance.logic.mod.walker.alternativeTarget, runId);
        bridge.pushArrowReset(BridgeCommands::primaryTrail(runId));
        bridge.pushArrowReset(BridgeCommands::modulatorTrail(runId));
    }

    previewEventManager.scheduler.clear();
    previewEventManager.dispatcher.flagScheduler.clear();
    previewTraversals.clear();
}

void TraversalSession::startReplayFromRoot(const DispatchContext& context, NoteOutput replayOutput) noexcept [[clang::nonblocking]]
{
    const DispatchContext replayContext { context.nodes, context.traversalMap, replayMidi,
                                          context.sampleRate, context.tempoMultiplier,
                                          context.velocityScale, context.transpose, replayOutput, context.graphGeneration,
                                          context.renderedOffline };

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
        eventManager.bridge.recording.clockMs += NodeInfo::millisecondsPerSecond * chunkSamples / sampleRate;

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
    eventManager.bridge.deliverRecording();

    for (const auto& [runId, instance] : traversals.entries()) {
        eventManager.bridge.pushTrace({ BridgeCommands::ConsoleKind::RunStarted, ScriptPrintKind::Line, 0, runId, instance.logic.traversal.key.typeId, instance.logic.primary.target, 0 });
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
    const AudioUIBridge& bridge = eventManager.bridge;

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

    for (const auto& note : eventManager.scheduler.activeNotes) {
        checkpoint.notes.push(note);
    }

    checkpoint.starts    = eventManager.dispatcher.flagScheduler.pendingStarts;
    checkpoint.recording = bridge.recording;
    checkpoint.settings  = replaySettings;
    checkpoint.position  = replayPosition;
}

bool TraversalSession::restoreCheckpoint(const DispatchContext& context, double targetSamples) noexcept [[clang::nonblocking]]
{
    AudioUIBridge& bridge    = eventManager.bridge;
    NoteScheduler& scheduler = eventManager.scheduler;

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

    for (const auto& note : checkpoint.notes) {
        scheduler.activeNotes.push(note);

        if (NoteScheduler::isNoteSounding(note)) {
            ++scheduler.budget.soundingNotes;
        }
    }

    eventManager.dispatcher.flagScheduler.pendingStarts = checkpoint.starts;
    bridge.recording                                    = checkpoint.recording;
    replayPosition                                      = checkpoint.position;
    replayRemainingSamples                             -= checkpoint.position;

    return true;
}

NodeInfo::Id TraversalSession::homeRootId(const TraversalPool::Instance& instance) noexcept [[clang::nonblocking]]
{
    if (instance.runtime.originRootId.has_value()) {
        return *instance.runtime.originRootId;
    }

    return instance.logic.rootId;
}
