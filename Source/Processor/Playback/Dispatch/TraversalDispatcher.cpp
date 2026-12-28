module SequenceTree.Processor;

import "JuceKit/JuceProcessor.h";
import "JuceKit/TrustedNonblocking.h";

TraversalDispatcher::TraversalDispatcher(NoteScheduler& s, BridgeWriter& writer)
    : flagScheduler     (*this, writer.bridge),
      display           (writer),
      stepper           (display, writer),
      scheduler         (s),
      writer            (writer),
      chordScheduler    (s, writer),
      crossRootScheduler(*this, s, writer)
{
}

void TraversalDispatcher::startRun(const RunStart& start, const DispatchContext& context) noexcept [[clang::nonblocking]]
{
    const GraphSnapshot::Node& startNode = start.startNode;

    const NodeInfo::Id rootId = startNode.graphID;

    const TraversalInfo::Key key = start.traversal.key;

    const GraphSnapshot::Node* const rootNode = context.nodes.find(rootId);

    TraversalPool& runs = context.traversalMap;

    std::optional<int> runId;

    TraversalPool::Instance* instance = nullptr;

    if (start.runtime.isSpawned()) {
        runId = runs.findRunFor(rootId, key);
    }

    if (runId.has_value()) {
        instance = runs.find(*runId);
    }

    if (rootNode == nullptr || (instance != nullptr && instance->logic.shouldTraverse())) {
        return;
    }

    if (instance == nullptr) {
        runId    = runs.nextRunId();
        instance = runs.acquire(*runId, rootId, start.traversal);
    }

    if (instance == nullptr) {
        writer.bridge.traversalsDropped.store(true);

        return;
    }

    instance->runtime = start.runtime;

    instance->logic.begin(context.nodes, startNode.nodeID, rootNode->graphLoopLimit);

    writer.pushTrace({ BridgeCommands::ConsoleKind::RunStarted, ScriptPrintKind::Line, 0, runId, key.typeId, startNode.nodeID, 0 });

    writer.highlightNode(startNode, BridgeCommands::HighlightKind::Show, *runId, key.typeId);

    if (instance->logic.continueSeeding(context.nodes, seedVisitsLeft)) {
        pushNote(startNode, *runId, context, start.sample);
    }
}

void TraversalDispatcher::startSeededRuns(const DispatchContext& context) noexcept [[clang::nonblocking]]
{
    const auto isWaiting = [](const TraversalPool::Entry& entry) noexcept [[clang::nonblocking]] { return entry.second.logic.seeding.has_value(); };

    while (seedVisitsLeft > 0) {
        auto runs = context.traversalMap.entries();

        const auto waiting = std::ranges::find_if(runs, isWaiting);

        if (waiting == runs.end()) {
            return;
        }

        auto& [waitingRunId, instance] = *waiting;

        const int runId = waitingRunId;

        if (! instance.logic.continueSeeding(context.nodes, seedVisitsLeft)) {
            return;
        }

        const GraphSnapshot::Node* const startNode = context.nodes.find(instance.logic.primary.target);

        if (startNode == nullptr) {
            context.traversalMap.erase(runId);

            continue;
        }

        if (instance.runtime.stopRequested) {
            stopTraversal(instance, startNode->nodeID, runId);

            continue;
        }

        pushNote(*startNode, runId, context, 0.0);
    }
}

void TraversalDispatcher::pushNote(const GraphSnapshot::Node& node, int runId, const DispatchContext& context, double sample,
                                   bool isPrimaryRepeat) noexcept [[clang::nonblocking]]
{
    const GraphSnapshot::NodeMap& nodes = context.nodes;

    TraversalPool::Instance* const traversalInstance = context.traversalMap.find(runId);

    BridgeCommands::TrailSource trailSource = BridgeCommands::TrailSource::Live;

    if (traversalInstance == nullptr) {
        TRUSTED_NONBLOCKING(jassertfalse);

        return;
    }

    if (dispatchDepth >= maxDispatchDepth) {
        writer.bridge.traversalsDropped.store(true);

        context.traversalMap.erase(runId);

        return;
    }

    TraversalLogic& traversalLogic = traversalInstance->logic;

    const Walker shownModulator = traversalLogic.mod.walker;

    const int typeId = traversalLogic.traversal.key.typeId;

    if (traversalLogic.mode == TraversalMode::Preview) {
        trailSource = BridgeCommands::TrailSource::Preview;
    }

    const ModulatorWalk::Change modulatorChange = traversalLogic.mod.followMainWalk(nodes, traversalLogic.childSelector, node, isPrimaryRepeat);

    display.showModulatorStep(shownModulator, modulatorChange, traversalLogic.mod, nodes, runId, typeId);

    const TraversalLogic::ModulatorStep modulatorStep = traversalLogic.decideNextModulator(nodes);

    const NotePlan plan(node, context, *traversalInstance, modulatorStep);

    const NoteDispatch dispatch {
        .node             = node,
        .traversal        = traversalLogic,
        .runId            = runId,
        .duration         = plan.duration,
        .soundingDuration = plan.soundingDuration,
        .wallClockMs      = plan.wallClockMs,
        .typeId           = typeId,
        .sample           = sample,
        .tempoMultiplier  = plan.tempoMultiplier,
        .source           = trailSource
    };

    ++dispatchDepth;

    startNote(dispatch, plan, context);

    --dispatchDepth;
}

void TraversalDispatcher::handleExpiredNote(const NoteScheduler::ActiveNote& expiredNote,
                                            double expiryTime,
                                            const DispatchContext& context) noexcept [[clang::nonblocking]]
{
    const int runId = expiredNote.runId;

    const NodeInfo::Kind kind = expiredNote.nodeType;

    TraversalPool::Instance* const traversalInstance = context.traversalMap.find(runId);

    int repeatValue = NodeInfo::defaultRepeatValue;

    if (traversalInstance == nullptr) {
        writer.highlightNode(expiredNote.nodeId, BridgeCommands::HighlightKind::Hide, runId);

        return;
    }

    TraversalLogic&   traversal = traversalInstance->logic;
    TraversalRuntime& runtime   = traversalInstance->runtime;

    if (expiredNote.isConnectionTrigger) {
        crossRootScheduler.finishConnection(expiredNote.nodeId, traversal, runId, context, expiryTime);

        return;
    }

    if (runtime.stopRequested) {
        stopTraversal(*traversalInstance, expiredNote.nodeId, runId);

        return;
    }

    if (kind != NodeInfo::Kind::Root && kind != NodeInfo::Kind::Node) {
        return;
    }

    const GraphSnapshot::Node* const currentNode = context.nodes.find(expiredNote.nodeId);
    const GraphSnapshot::Node* const alternative = TraversalRule::voicedAlternative(context.nodes, traversal.childSelector.nodeState, expiredNote.nodeId);

    if (alternative != nullptr) {
        repeatValue = alternative->repeatValue;
    }
    else if (currentNode != nullptr) {
        repeatValue = currentNode->repeatValue;
    }

    runtime.repeatCount++;

    if (currentNode != nullptr && runtime.repeatCount < repeatValue) {
        pushNote(*currentNode, runId, context, expiryTime, true);

        return;
    }

    runtime.repeatCount = 0;

    stepTraversal(*traversalInstance, runId, context, expiryTime);
}

void TraversalDispatcher::startNote(const NoteDispatch& dispatch, const NotePlan& plan, const DispatchContext& context) noexcept [[clang::nonblocking]]
{
    if (! scheduleNoteSound(dispatch, plan, context)) {
        display.clearWalk(dispatch.traversal, dispatch.node.nodeID, dispatch.runId);

        context.traversalMap.erase(dispatch.runId);

        return;
    }

    display.showNoteProgress(dispatch, plan, context.nodes);

    crossRootScheduler.scheduleConnections(dispatch, context);

    flagScheduler.dispatchFlags(dispatch, plan.nodeCount, context);
}

void TraversalDispatcher::stopTraversal(TraversalPool::Instance& instance, NodeInfo::Id shownNodeId, int runId) noexcept [[clang::nonblocking]]
{
    TraversalLogic& traversal = instance.logic;

    const int typeId = traversal.traversal.key.typeId;

    display.clearWalk(traversal, shownNodeId, runId);

    traversal.stop();

    instance.runtime.repeatCount = 0;

    writer.pushTrace({ BridgeCommands::ConsoleKind::RunEnded, ScriptPrintKind::Line, 0, runId, typeId, shownNodeId, 0 });
}

void TraversalDispatcher::stepTraversal(TraversalPool::Instance& instance, int runId, const DispatchContext& context, double expiryTime) noexcept [[clang::nonblocking]]
{
    TraversalLogic&   traversal = instance.logic;
    TraversalRuntime& runtime   = instance.runtime;

    runtime.scriptNote = stepper.step(instance, runId, context);

    const GraphSnapshot::Node* nextEntry = context.nodes.find(traversal.primary.target);

    if (runtime.scriptNote.kind != ScriptNote::Kind::Default) {
        nextEntry = context.nodes.find(runtime.scriptNote.nodeId);
    }

    if (traversal.shouldTraverse()) {
        if (nextEntry != nullptr) {
            pushNote(*nextEntry, runId, context, expiryTime);
        }

        return;
    }

    writer.pushTrace({ BridgeCommands::ConsoleKind::RunEnded, ScriptPrintKind::Line, 0, runId, traversal.traversal.key.typeId, traversal.primary.target, 0 });

    if (traversal.mod.isActive()) {
        display.hideModulator(traversal.mod.walker, runId, traversal.traversal.key.typeId);

        writer.pushArrowReset(BridgeCommands::modulatorTrail(runId));
    }
}

bool TraversalDispatcher::scheduleNoteSound(const NoteDispatch& dispatch, const NotePlan& plan, const DispatchContext& context) noexcept [[clang::nonblocking]]
{
    const int chordTranspose = plan.transpose + plan.scriptTranspose;

    const bool isAudible   = plan.voicing.sound == NoteScheduler::Sound::Audible;
    const bool splitsSound = isAudible && plan.soundingDuration != plan.duration;
    const bool voiceSounds = splitsSound && plan.soundingDuration > 0;
    const bool chordSounds = isAudible && (voiceSounds || ! splitsSound);

    NoteScheduler::NoteVoicing stepVoicing = plan.voicing;

    const NoteScheduler::NoteTiming stepTiming { .runId = dispatch.runId, .duration = plan.duration, .sample = dispatch.sample, .tempoMultiplier = plan.tempoMultiplier };

    NoteScheduler::NoteTiming voiceTiming = stepTiming;

    voiceTiming.duration = plan.soundingDuration;

    if (splitsSound) {
        stepVoicing.sound = NoteScheduler::Sound::Silent;
    }

    if (! scheduler.scheduleNote(dispatch.node, NoteScheduler::NoteRole::Stepping, NoteScheduler::NoteTrigger::Step, stepTiming, context, stepVoicing)) {
        return false;
    }

    if (voiceSounds) {
        scheduler.scheduleNote(dispatch.node, NoteScheduler::NoteRole::Voice, NoteScheduler::NoteTrigger::Step, voiceTiming, context, plan.voicing);
    }

    if (chordSounds) {
        chordScheduler.scheduleChord(dispatch, context, plan.nodeCount, chordTranspose);
    }

    return true;
}
