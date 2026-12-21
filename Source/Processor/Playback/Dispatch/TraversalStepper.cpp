module SequenceTree.Processor;

import "Libraries/JuceProcessor.h";
import "Libraries/Scripting.h";
import SequenceTree.Core;
import std;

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

    mainRun = {};

    runId.reset();
    traversalId.reset();
    reports.runId.reset();
    reports.traversalId.reset();

    return steppedNote;
}

AdvanceResult TraversalStepper::advance(int steps) noexcept [[clang::nonblocking]]
{
    if (mainRun.instance == nullptr) {
        return TraversalEnded {};
    }

    TraversalLogic&   traversal = mainRun.instance->logic;
    TraversalRuntime& runtime   = mainRun.instance->runtime;

    const DispatchContext& context = *mainRun.context;

    if (steps < 1 && traversal.shouldTraverse() && traversal.primary.target.has_value()) {
        return *traversal.primary.target;
    }

    const TraversalLogic::StepResult step = traversal.handleNodeEvent(context.nodes, steps);

    display.showStep(step, context.nodes, *runId, traversal.traversal.key.typeId);

    applyTreeJump(step, traversal, runtime, context);

    bridge.pushTrace({ BridgeCommands::ConsoleKind::StepAdvanced, ScriptPrintKind::Line, 0, runId, traversalId, traversal.primary.target, steps });

    if (!traversal.shouldTraverse() || ! traversal.primary.target.has_value()) {
        return TraversalEnded {};
    }

    return *traversal.primary.target;
}

double TraversalStepper::noteDuration(NodeInfo::Id nodeId) noexcept [[clang::nonblocking]]
{
    if (mainRun.instance == nullptr) {
        return 0;
    }

    TraversalLogic& traversal = mainRun.instance->logic;

    const GraphSnapshot::NodeMap& nodes = mainRun.context->nodes;

    const AlternativeVoice voice = traversal.childSelector.nodeState.getVoice(nodeId);

    const NodeInfo::Id* const alternativeId = std::get_if<NodeInfo::Id>(&voice);

    const GraphSnapshot::Node* const node        = nodes.find(nodeId);
    const GraphSnapshot::Node*       alternative = nullptr;
    const GraphSnapshot::Node*       voiced      = node;
    const GraphSnapshot::Node*       nextTarget  = nullptr;

    if (alternativeId != nullptr) {
        alternative = nodes.find(*alternativeId);
    }

    if (node == nullptr) {
        return 0;
    }

    if (alternative != nullptr && !node->notes.empty()) {
        voiced = alternative;
    }

    if (nodeId == traversal.primary.target) {
        nextTarget = traversal.peekNextTarget(nodes);
    }

    const int visitCount = traversal.childSelector.nodeState.get(NodeStateSlot::Count, voiced->nodeID) + 1;

    const std::optional<std::size_t> danglingIndex = TraversalRule::selectDanglingArrow(*voiced, visitCount, traversal.traversal.key);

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

    int jumpedFromRoot = 0;

    if (step.kind != TraversalLogic::StepResult::Kind::JumpedToTree) {
        return;
    }

    if (step.jumpedFromRootId.has_value()) {
        jumpedFromRoot = std::to_underlying(*step.jumpedFromRootId);
    }

    bridge.pushTrace({ BridgeCommands::ConsoleKind::TreeJumped, ScriptPrintKind::Line, 0, runId, traversalId, traversal.rootId, jumpedFromRoot });

    if (! runtime.originRootId.has_value()) {
        runtime.originRootId = step.jumpedFromRootId;
    }

    if (traversal.mode == TraversalMode::Preview) {
        return;
    }

    if (rootNode != nullptr) {
        traversal.loop.limit = rootNode->graphLoopLimit;
    }
}
