module;

#include "Libraries/JuceMacros.h"

module SequenceTree.Processor;

import SequenceTree.Core;
import SequenceTree.Libraries;
import std;

TraversalDispatcher::TraversalDispatcher(NoteScheduler& s, AudioUIBridge& b)
    : flagScheduler     (*this, b),
      display           (b),
      stepper           (display, b),
      scheduler         (s),
      bridge            (b),
      chordScheduler    (s, b),
      crossRootScheduler(*this, s, b)
{
}

void TraversalDispatcher::pushNote(const GraphSnapshot::Node& node, int runId, const DispatchContext& context, double sample,
                                   bool isPrimaryRepeat) noexcept [[clang::nonblocking]]
{
    const GraphSnapshot::NodeMap& nodes = context.nodes;

    TraversalPool::Instance* const traversalInstance = context.traversalMap.find(runId);

    if (traversalInstance == nullptr) {
        jassertfalse;

        return;
    }

    if (dispatchDepth >= maxDispatchDepth) {
        bridge.traversalsDropped.store(true);

        context.traversalMap.erase(runId);

        return;
    }

    ++dispatchDepth;

    TraversalLogic& traversalLogic = traversalInstance->logic;

    const TraversalInfo::Key activeKey = traversalLogic.traversal.key;

    const Walker shownModulator = traversalLogic.mod.walker;

    const ModulatorWalk::Change modulatorChange = traversalLogic.mod.followMainWalk(nodes, traversalLogic.childSelector, node, isPrimaryRepeat);

    display.showModulatorStep(shownModulator, modulatorChange, traversalLogic.mod, nodes, runId, activeKey.typeId);

    const NotePlan plan(node, context, traversalLogic, traversalInstance->runtime.scriptNote);

    BridgeCommands::TrailSource trailSource = BridgeCommands::TrailSource::Live;

    if (traversalLogic.mode == TraversalMode::Preview) {
        trailSource = BridgeCommands::TrailSource::Preview;
    }

    const double wallClockDuration = plan.duration / plan.tempoMultiplier;

    const int wallClockMs = static_cast<int>(juce::jlimit(0.0, NodeInfo::maximumDurationMs, wallClockDuration));

    const NoteDispatch dispatch {
        .node             = node,
        .traversal        = traversalLogic,
        .runId            = runId,
        .duration         = plan.duration,
        .soundingDuration = plan.soundingDuration,
        .wallClockMs      = wallClockMs,
        .typeId           = activeKey.typeId,
        .sample           = sample,
        .tempoMultiplier  = plan.tempoMultiplier,
        .source           = trailSource
    };

    const NoteScheduler::NoteTiming stepTiming { .runId = runId, .duration = plan.duration, .sample = sample, .tempoMultiplier = plan.tempoMultiplier };

    const bool scheduled = scheduleNoteSound(dispatch, plan, stepTiming, context);

    if (! scheduled) {
        display.clearWalk(traversalLogic, node.nodeID, runId);

        context.traversalMap.erase(runId);

        --dispatchDepth;

        return;
    }

    display.showNoteProgress(dispatch, plan, nodes);

    crossRootScheduler.scheduleConnections(dispatch, context);

    flagScheduler.dispatchFlags(node, activeKey, plan.nodeCount, stepTiming, context);

    --dispatchDepth;
}

void TraversalDispatcher::handleExpiredNote(const NoteScheduler::ActiveNote& expiredNote,
                                            double expiryTime,
                                            const DispatchContext& context) noexcept [[clang::nonblocking]]
{
    const GraphSnapshot::NodeMap& nodes = context.nodes;

    int runId = expiredNote.runId;

    TraversalPool::Instance* const traversalInstance = context.traversalMap.find(runId);

    auto type = expiredNote.nodeType;

    if (traversalInstance == nullptr) {
        bridge.highlightNode(expiredNote.nodeId, BridgeCommands::HighlightKind::Hide, runId);

        return;
    }

    TraversalLogic&   traversal = traversalInstance->logic;
    TraversalRuntime& runtime   = traversalInstance->runtime;

    if (runtime.pendingRemoval) {
        display.clearWalk(traversal, expiredNote.nodeId, runId);

        context.traversalMap.erase(runId);

        return;
    }

    jassert(nodes.find(traversal.primary.target) != nullptr);

    if (type == NodeInfo::Kind::Root && expiredNote.isConnectionTrigger) {
        crossRootScheduler.finishConnection(expiredNote.nodeId, traversal, runId, context, expiryTime);
    }
    else if (type == NodeInfo::Kind::Root|| type == NodeInfo::Kind::Node) {
        const GraphSnapshot::Node* currentEntry = nodes.find(expiredNote.nodeId);

        int repeatValue = 1;

        if (currentEntry != nullptr) {
            const GraphSnapshot::Node& currentNode = *currentEntry;

            const AlternativeVoice activeVoice = traversal.childSelector.nodeState.getVoice(currentNode.nodeID);

            const NodeInfo::Id* const activeAltId = std::get_if<NodeInfo::Id>(&activeVoice);

            if (activeAltId != nullptr) {
                const GraphSnapshot::Node* altNode = nodes.find(*activeAltId);

                repeatValue = 1;

                if (altNode != nullptr) {
                    repeatValue = altNode->repeatValue;
                }
            } else {
                repeatValue = currentNode.repeatValue;
            }
        }

        runtime.repeatCount++;

        if (currentEntry != nullptr && runtime.repeatCount < repeatValue) {
            pushNote(*currentEntry, runId, context, expiryTime, true);
        } else {
            runtime.repeatCount = 0;

            stepTraversal(*traversalInstance, runId, context, expiryTime);
        }
    }
}

TraversalPool::Instance* TraversalDispatcher::prepareTraversal(int runId, NodeInfo::Id rootId, NodeInfo::Id startNodeId,
                                                             const TraversalInfo::Settings& traversal, const DispatchContext& context) noexcept [[clang::nonblocking]]
{
    TraversalPool::Instance* instance = context.traversalMap.find(runId);

    if (instance == nullptr) {
        instance = context.traversalMap.acquire(runId, rootId, traversal);
    }

    if (instance == nullptr) {
        bridge.traversalsDropped.store(true);

        return nullptr;
    }

    int graphLoopLimit = instance->logic.loop.limit;

    const GraphSnapshot::Node* const rootNode = context.nodes.find(rootId);

    if (rootNode != nullptr) {
        graphLoopLimit = rootNode->graphLoopLimit;
    }

    instance->runtime = {};

    instance->logic.begin(context.nodes, startNodeId, graphLoopLimit);

    bridge.pushTrace({ BridgeCommands::ConsoleKind::RunStarted, ScriptPrintKind::Line, 0, runId, traversal.key.typeId, startNodeId, 0 });

    return instance;
}

void TraversalDispatcher::stepTraversal(TraversalPool::Instance& instance, int runId,
                                        const DispatchContext& context, double expiryTime)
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

    bridge.pushTrace({ BridgeCommands::ConsoleKind::RunEnded, ScriptPrintKind::Line, 0, runId, traversal.traversal.key.typeId, traversal.primary.target, 0 });

    if (traversal.mod.isActive()) {
        display.hideModulator(traversal.mod.walker, runId, traversal.traversal.key.typeId);

        bridge.pushArrowReset(BridgeCommands::modulatorTrail(runId));
    }
}

bool TraversalDispatcher::scheduleNoteSound(const NoteDispatch& dispatch, const NotePlan& plan, const NoteScheduler::NoteTiming& stepTiming,
                                            const DispatchContext& context) noexcept [[clang::nonblocking]]
{
    const int chordTranspose = plan.transpose + plan.scriptTranspose;

    const bool isAudible   = plan.voicing.sound == NoteScheduler::Sound::Audible;
    const bool splitsSound = isAudible && plan.soundingDuration != plan.duration;
    const bool voiceSounds = splitsSound && plan.soundingDuration > 0;
    const bool chordSounds = isAudible && (voiceSounds || ! splitsSound);

    NoteScheduler::NoteVoicing stepVoicing = plan.voicing;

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
