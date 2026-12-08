#include "TraversalSession.h"
#include "Core/Model/ArrowInfo.h"
#include "Core/Model/TrustedNonblocking.h"
#include "EventManager.h"

#include <algorithm>

TraversalSession::TraversalSession(EventManager& eventManager, EventManager& previewEventManager)
    : traversals         (maxConcurrentTraversals, NodeRowSlab::playbackRowCapacity, NativeTraversalRule::instance()),
      previewTraversals  (maxPreviewTraversals,    NodeRowSlab::previewRowCapacity,  NativeTraversalRule::instance()),
      eventManager       (eventManager),
      previewEventManager(previewEventManager)
{
    traversals.reportHost          = &eventManager.dispatcher.stepper.reports;
    previewTraversals.reportHost   = &previewEventManager.dispatcher.stepper.reports;
    previewTraversals.mode         = TraversalMode::Preview;
    previewTraversals.runIdCounter = previewRunIdBase;

    activeRootIdScratch.reserve(scratchCapacity);
    restartRootScratch .reserve(scratchCapacity);
    removedRunIdScratch.reserve(maxConcurrentTraversals);

    replayMidi.ensureSize(replayMidiCapacityBytes);
}

void TraversalSession::clearTraversals() noexcept [[clang::nonblocking]]
{
    eventManager.dispatcher.flagScheduler.clear();

    eventManager.bridge.pushArrowReset(BridgeCommands::allTrails);

    traversals.clear();
}

void TraversalSession::setTraversalScript(const RTScript* script) noexcept [[clang::nonblocking]]
{
    const RTScript* activeScript = nullptr;

    if (script != nullptr && !script->isEmpty()) {
        activeScript = script;
    }

    traversals.script        = activeScript;
    previewTraversals.script = activeScript;

    for (auto& [runId, instance] : traversals.entries()) {
        instance.logic.script = activeScript;
    }

    for (auto& [runId, instance] : previewTraversals.entries()) {
        instance.logic.script = activeScript;
    }
}

void TraversalSession::silenceAllNotes(juce::MidiBuffer& midiMessages) noexcept [[clang::nonblocking]]
{
    for (const auto& note : eventManager.scheduler.activeNotes) {
        eventManager.scheduler.sendNoteOff(note, midiMessages, 0);
    }

    eventManager.bridge.clearAllHighlights();
    eventManager.bridge.pushArrowReset(BridgeCommands::allTrails);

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

    for (const auto& note : eventManager.scheduler.activeNotes) {
        eventManager.scheduler.sendNoteOff(note, midiMessages, 0);
    }

    playback = Playback::Suspended;
}

void TraversalSession::resumeSuspendedNotes(const DispatchContext& context) noexcept [[clang::nonblocking]]
{
    for (auto& note : eventManager.scheduler.activeNotes) {
        eventManager.scheduler.sendNoteOn(note, context, 0);
    }

    playback = Playback::Live;
}

int TraversalSession::homeRootId(const TraversalPool::Instance& instance) noexcept [[clang::nonblocking]]
{
    if (instance.runtime.originRootId != -1) {
        return instance.runtime.originRootId;
    }

    return instance.logic.rootId;
}

void TraversalSession::restartActiveTraversals(const DispatchContext& context) noexcept [[clang::nonblocking]]
{
    restartRootScratch.clear();
    eventManager.dispatcher.flagScheduler.clear();

    for (const auto& [runId, instance] : traversals.entries()) {
        if (instance.runtime.isSpawned()) {
            continue;
        }

        const int rootId = homeRootId(instance);

        if (std::ranges::find(restartRootScratch, rootId) == restartRootScratch.end() && restartRootScratch.size() < restartRootScratch.capacity()) {
            TRUSTED_NONBLOCKING(restartRootScratch.push_back(rootId));
        }
    }

    eventManager.bridge.pushArrowReset(BridgeCommands::allTrails);

    traversals.clear();

    for (int rootId : restartRootScratch) {
        const GraphSnapshot::Node* rootNode = context.nodes.find(rootId);

        if (rootNode == nullptr) {
            continue;
        }

        for (const TraversalInfo::Settings& assigned : rootNode->traversals) {
            startTraversal(*rootNode, assigned, context);
        }
    }
}

void TraversalSession::syncWithGraph(const DispatchContext& context, std::uint64_t graphGeneration) noexcept [[clang::nonblocking]]
{
    if (graphGeneration == syncedGraphGeneration
        && traversals.epoch == syncedPoolEpoch) {
        return;
    }

    syncActiveTraversals(context.nodes);

    removeDeletedTraversals(context.nodes, context.midiMessages);

    startMissingTraversals(context);

    syncTraversalLoopLimits(context);

    syncedGraphGeneration = graphGeneration;
    syncedPoolEpoch       = traversals.epoch;
}

void TraversalSession::playPreview(const DispatchContext& context, int numSamples) noexcept [[clang::nonblocking]]
{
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
            if (instance.logic.loop.returnId != -1) {
                instance.logic.loop.limit = loopLimit;
            }
        }
    };

    TRUSTED_NONBLOCKING(previewRequests.drain(applyRequest));

    previewEventManager.followTempo(context.tempoMultiplier);

    if (previewTraversals.empty()) {
        return;
    }

    previewEventManager.processEvents(numSamples, context);
}

void TraversalSession::beginReplay(const DispatchContext& context, double targetSamples) noexcept [[clang::nonblocking]]
{
    const bool heardAtOnce = targetSamples < 1.0;

    NoteOutput replayOutput = NoteOutput::Discarded;

    if (heardAtOnce) {
        replayOutput = NoteOutput::Heard;
    }

    silenceAllNotes(context.midiMessages);

    clearTraversals();

    eventManager.bridge.beginRecording();

    playback              = Playback::Replaying;
    replayRemainingSamples = targetSamples;

    const DispatchContext replayContext { context.nodes, context.traversalMap, replayMidi,
                                          context.sampleRate, context.tempoMultiplier,
                                          context.velocityScale, context.transpose, replayOutput };

    TRUSTED_NONBLOCKING(replayMidi.clear());

    const int heardBlockBytes = eventManager.scheduler.budget.blockBytes;

    startTraversalsFromFirstRoot(replayContext);

    if (!heardAtOnce) {
        eventManager.scheduler.budget.blockBytes = heardBlockBytes;
    }
}

bool TraversalSession::startTraversalsFromFirstRoot(const DispatchContext& context) noexcept [[clang::nonblocking]]
{
    const int rootId = context.nodes.startRootId;

    const GraphSnapshot::Node* const rootNode = context.nodes.find(rootId);

    if (rootNode == nullptr) {
        return false;
    }

    for (const TraversalInfo::Settings& traversal : rootNode->traversals) {
        startTraversal(*rootNode, traversal, context);
    }

    return true;
}

TraversalSession::Playback TraversalSession::continueReplay(const DispatchContext& context,
                                                            std::uint64_t graphGeneration, int numSamples,
                                                            bool playing) noexcept [[clang::nonblocking]]
{
    const bool heardAtOnce = playing && replayRemainingSamples < 1.0;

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
                                          context.velocityScale, context.transpose, replayOutput };

    syncWithGraph(replayContext, graphGeneration);

    const double budgetMs  = ArrowInfo::millisecondsPerSecond * replayShareOfBlock * numSamples / context.sampleRate;
    const double startedMs = TRUSTED_NONBLOCKING(juce::Time::getMillisecondCounterHiRes());

    while (replayRemainingSamples >= 1.0
           && (renderingOffline || TRUSTED_NONBLOCKING(juce::Time::getMillisecondCounterHiRes()) - startedMs < budgetMs)) {
        const int chunkSamples = static_cast<int>(juce::jmin(replayRemainingSamples, replayChunkSamples));

        eventManager.processEvents(chunkSamples, replayContext);

        TRUSTED_NONBLOCKING(replayMidi.clear());

        eventManager.scheduler.budget.blockBytes = heardBlockBytes;

        replayRemainingSamples -= chunkSamples;
        eventManager.bridge.recordClockMs += ArrowInfo::millisecondsPerSecond * chunkSamples / context.sampleRate;
    }

    if (replayRemainingSamples >= 1.0) {
        if (playing) {
            replayRemainingSamples += numSamples;
        }

        return Playback::Replaying;
    }

    eventManager.bridge.deliverRecording();

    for (const auto& [runId, instance] : traversals.entries()) {
        eventManager.bridge.pushTrace({ BridgeCommands::ConsoleKind::RunStarted, ScriptPrintKind::LineEnd, 0, runId, instance.logic.traversal.key.typeId, instance.logic.primary.target, 0, 0.0 });
    }

    if (playing) {
        TRUSTED_NONBLOCKING(context.midiMessages.addEvents(replayMidi, 0, -1, 0));
    }

    TRUSTED_NONBLOCKING(replayMidi.clear());

    playback = Playback::Cued;

    if (playing) {
        playback = Playback::Live;
    }

    return playback;
}

void TraversalSession::syncActiveTraversals(const GraphSnapshot::NodeMap& nodes)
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

        if (!stillAssigned && removedRunIdScratch.size() < removedRunIdScratch.capacity()) {
            TRUSTED_NONBLOCKING(removedRunIdScratch.push_back(runId));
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

        const int rootId = homeRootId(instance);

        if (std::ranges::find(activeRootIdScratch, rootId) == activeRootIdScratch.end() && activeRootIdScratch.size() < activeRootIdScratch.capacity()) {
            TRUSTED_NONBLOCKING(activeRootIdScratch.push_back(rootId));
        }
    }

    auto isActive = [this](int rootId, const TraversalInfo::Key& key) {
        for (const auto& [runId, instance] : traversals.entries()) {
            if (homeRootId(instance) == rootId && instance.logic.traversal.key == key) {
                return true;
            }
        }

        return false;
    };

    for (int rootId : activeRootIdScratch) {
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

void TraversalSession::syncTraversalLoopLimits(const DispatchContext& context)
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
    const int rootId = rootNode.nodeID;
    const int runId  = traversals.nextRunId();

    TraversalPool::Instance* acquired = traversals.acquire(runId, rootId, traversal);

    if (acquired == nullptr) {
        return;
    }

    acquired->logic.begin(context.nodes, rootId, rootNode.graphLoopLimit);

    eventManager.bridge.pushTrace({ BridgeCommands::ConsoleKind::RunStarted, ScriptPrintKind::LineEnd, 0, runId, traversal.key.typeId, rootId, 0, 0.0 });

    eventManager.bridge.highlightNode(rootNode, BridgeCommands::HighlightKind::Show, runId, traversal.key.typeId);

    eventManager.dispatcher.pushNote(rootNode, runId, context, 0);
}

void TraversalSession::stopTraversalNotes(int runId, juce::MidiBuffer& midiMessages)
{
    auto& activeNotes = eventManager.scheduler.activeNotes;

    for (int i = static_cast<int>(activeNotes.size()) - 1; i >= 0; --i) {
        auto& note = activeNotes[i];

        const int stoppedNodeId = note.nodeId;

        if (note.runId != runId || note.role != NoteScheduler::NoteRole::Stepping) {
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

    int                 alternativeId = -1;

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
        return;
    }

    instance->logic.childSelector.selectionRandom = (instance->logic.childSelector.selectionRandom ^ static_cast<unsigned int>(runId) * TraversalLogic::seedInstanceMultiplier) | 1u;

    instance->logic.beginPreview(context.nodes, hostNode->nodeID, alternativeId);

    previewEventManager.bridge.highlightNode(*clickedNode, BridgeCommands::HighlightKind::Show, runId, traversal.key.typeId);

    previewEventManager.dispatcher.pushNote(*hostNode, runId, context, 0);
}

void TraversalSession::stopPreview(juce::MidiBuffer& midiMessages)
{
    AudioUIBridge& bridge = previewEventManager.bridge;

    for (const auto& note : previewEventManager.scheduler.activeNotes) {
        previewEventManager.scheduler.sendNoteOff(note, midiMessages, 0);

        bridge.highlightNode(note.nodeId, BridgeCommands::HighlightKind::Hide, note.runId);
    }

    for (const auto& [runId, instance] : previewTraversals.entries()) {
        bridge.highlightNode(instance.logic.primary.target,               BridgeCommands::HighlightKind::Hide, runId);
        bridge.highlightNode(instance.logic.primary.alternativeTarget,    BridgeCommands::HighlightKind::Hide, runId);
        bridge.highlightNode(instance.logic.mod.walker.target,            BridgeCommands::HighlightKind::Hide, runId);
        bridge.highlightNode(instance.logic.mod.walker.alternativeTarget, BridgeCommands::HighlightKind::Hide, runId);
        bridge.pushArrowReset(BridgeCommands::primaryTrail(runId));
        bridge.pushArrowReset(BridgeCommands::modulatorTrail(runId));
    }

    previewEventManager.scheduler.clear();
    previewEventManager.dispatcher.flagScheduler.clear();
    previewTraversals.clear();
}
