module;

#include "lua.h"

#include <cstddef>
#include <span>
#include <vector>

module SequenceTree.Processor;

import SequenceTree.Core;
import SequenceTree.Libraries;

TraversalStepper::TraversalStepper(TraversalDisplay& d, AudioUIBridge& b)
    : ScriptReporter(b),
      reports       (b),
      display       (d)
{
}

ScriptNote TraversalStepper::step(TraversalPool::Instance& instance, int stepRunId, const DispatchContext& context) noexcept [[clang::nonblocking]]
{
    TraversalLogic& traversal = instance.logic;

    const bool scriptHasMain = traversal.script != nullptr && traversal.script->mainRef != LUA_NOREF;

    mainRun             = { &instance, &context, {} };
    runId               = stepRunId;
    traversalId         = traversal.traversal.key.typeId;
    reports.runId       = runId;
    reports.traversalId = traversalId;

    if (scriptHasMain) {
        ScriptRun run(traversal.makeScriptContext(context.nodes, Walk::Primary, ScriptWrites::Commit, this));

        run.call(traversal.script->mainRef, {});

        if (mainRun.note.kind == ScriptNote::Kind::Default) {
            mainRun.note = { ScriptNote::Kind::Silent, traversal.primary.target };
        }
    }
    else {
        advance(1);
    }

    const ScriptNote steppedNote = mainRun.note;

    if (steppedNote.kind == ScriptNote::Kind::Played) {
        bridge.pushTrace({ BridgeCommands::ConsoleKind::NotePlayed, ScriptPrintKind::Line, 0, runId, traversalId, steppedNote.nodeId, steppedNote.pitch });
    }

    mainRun             = {};
    runId               = -1;
    traversalId         = -1;
    reports.runId       = -1;
    reports.traversalId = -1;

    return steppedNote;
}

int TraversalStepper::advance(int steps) noexcept [[clang::nonblocking]]
{
    if (mainRun.instance == nullptr) {
        return -1;
    }

    TraversalLogic&   traversal = mainRun.instance->logic;
    TraversalRuntime& runtime   = mainRun.instance->runtime;

    const DispatchContext& context = *mainRun.context;

    if (steps < 1 && traversal.shouldTraverse()) {
        return traversal.primary.target;
    }

    const TraversalLogic::StepResult step = traversal.handleNodeEvent(context.nodes, steps);

    display.showStep(step, context.nodes, runId, traversal.traversal.key.typeId);

    applyTreeJump(step, traversal, runtime, context);

    bridge.pushTrace({ BridgeCommands::ConsoleKind::StepAdvanced, ScriptPrintKind::Line, 0, runId, traversalId, traversal.primary.target, steps });

    if (!traversal.shouldTraverse()) {
        return -1;
    }

    return traversal.primary.target;
}

double TraversalStepper::noteDuration(int nodeId) noexcept [[clang::nonblocking]]
{
    if (mainRun.instance == nullptr) {
        return 0;
    }

    TraversalLogic& traversal = mainRun.instance->logic;

    const GraphSnapshot::NodeMap& nodes = mainRun.context->nodes;

    const GraphSnapshot::Node* const node        = nodes.find(nodeId);
    const GraphSnapshot::Node* const alternative = nodes.find(traversal.childSelector.nodeState.get(NodeStateSlot::ActiveAlternative, nodeId));
    const GraphSnapshot::Node*       voiced      = node;
    const GraphSnapshot::Node*       nextTarget  = nullptr;

    if (node == nullptr) {
        return 0;
    }

    if (alternative != nullptr && !node->notes.empty()) {
        voiced = alternative;
    }

    if (nodeId == traversal.primary.target) {
        nextTarget = traversal.peekNextTarget(nodes);
    }

    const int visitCount    = traversal.childSelector.nodeState.get(NodeStateSlot::Count, voiced->nodeID) + 1;
    const int danglingIndex = TraversalRule::selectDanglingArrow(*voiced, visitCount, traversal.traversal.key);

    return NotePlan::resolveDuration(*voiced, nextTarget, traversal.primary.last, nodes, danglingIndex).duration;
}

void TraversalStepper::playNote(const ScriptNote& note) noexcept [[clang::nonblocking]]
{
    if (mainRun.context == nullptr || mainRun.context->nodes.find(note.nodeId) == nullptr) {
        return;
    }

    mainRun.note = note;
}

void TraversalStepper::applyTreeJump(const TraversalLogic::StepResult& step, TraversalLogic& traversal, TraversalRuntime& runtime, const DispatchContext& context)
{
    const GraphSnapshot::Node* const rootNode = context.nodes.find(traversal.rootId);

    if (step.kind != TraversalLogic::StepResult::Kind::JumpedToTree) {
        return;
    }

    bridge.pushTrace({ BridgeCommands::ConsoleKind::TreeJumped, ScriptPrintKind::Line, 0, runId, traversalId, traversal.rootId, step.jumpedFromRootId });

    if (runtime.originRootId == -1) {
        runtime.originRootId = step.jumpedFromRootId;
    }

    if (traversal.mode == TraversalMode::Preview) {
        return;
    }

    if (rootNode != nullptr) {
        traversal.loop.limit = rootNode->graphLoopLimit;
    }
}
