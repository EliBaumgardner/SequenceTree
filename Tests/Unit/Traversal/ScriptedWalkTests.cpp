#include <catch2/catch_test_macros.hpp>

import SequenceTree.Core;
import SequenceTree.CoreTestSupport;
import std;

TEST_CASE("the default script leaves every walk to the built-in traversal", "[traversal][script]")
{
    const std::shared_ptr<ScriptProgram> script = compileProgram(defaultTraversalScriptSource());

    const int steps = 64;

    for (const GraphSnapshot::NodeMap& nodes : { chainShape(), countLimitShape(), switchCountShape(), subLoopShape(),
                                  triggerLimitShape(), weightedShape(), alternativeShape(1), alternativeShape(3),
                                  hostHoldWithAlternativeShape(), encapsulationShape(),
                                  stepIntoTreeShape(0), stepIntoTreeShape(2) }) {
        CHECK(walkPrimary(nodes, 1, steps, script.get())
              == walkPrimary(nodes, 1, steps));
    }
}

TEST_CASE("an advance that counts and picks like the built-in rule walks the same sequence", "[traversal][script]")
{
    const std::shared_ptr<ScriptProgram> script = compileProgram(countingAdvanceSource);

    const int steps = 64;

    for (const GraphSnapshot::NodeMap& nodes : { chainShape(), countLimitShape(), weightedShape() }) {
        CHECK(walkPrimary(nodes, 1, steps, script.get())
              == walkPrimary(nodes, 1, steps));
    }
}

TEST_CASE("a scripted modulator walk unfolds the same sequence as a scripted node traversal", "[traversal][parity][script]")
{
    const std::shared_ptr<ScriptProgram> script = compileProgram(countingAdvanceSource);

    const int steps = 48;

    for (const GraphSnapshot::NodeMap& nodes : { chainShape(), countLimitShape() }) {
        CHECK(walkModulator(mirrorAsModulators(nodes), 1, steps, script.get())
              == walkPrimary(nodes, 1, steps, script.get()));
    }
}

TEST_CASE("peeking with a scripted advance leaves the walk unchanged", "[traversal][script]")
{
    const std::shared_ptr<ScriptProgram> script = compileProgram(scriptWith(
        "function Traversal.init(self) self.moves = 0 end\n"
        "function Traversal.advance(self, numSteps)\n"
        "    self.moves += 1\n"
        "    current.count += 1\n"
        "    local options = {}\n"
        "    for _, child in children(current) do\n"
        "        if child ~= nil then table.insert(options, child) end\n"
        "    end\n"
        "    if #options == 0 then return nil end\n"
        "    return options[(self.moves + current.count) % #options + 1]\n"
        "end\n"));

    const int steps = 32;

    for (const GraphSnapshot::NodeMap& nodes : { countLimitShape(), weightedShape() }) {
        NodeRowSlab rows(ownRowCapacity);

        TraversalLogic stepped;
        TraversalLogic peeked;

        VisitedIds steppedWalk;
        VisitedIds peekedWalk;

        int owner = 0;

        for (TraversalLogic* logic : { &stepped, &peeked }) {
            logic->childSelector.nodeState.bind(rows, owner);

            logic->reset(NodeInfo::Id { 1 }, TraversalInfo::Settings {});
            logic->script     = script.get();
            logic->scriptSlot = owner++;
            logic->begin(nodes, NodeInfo::Id { 1 }, 0);
        }

        for (int step = 0; step < steps; ++step) {
            const GraphSnapshot::Node* const peekedTarget = peeked.peekNextTarget(nodes);

            const TraversalLogic::StepResult peekedStep = peeked.handleNodeEvent(nodes);

            steppedWalk.push_back(visitedId(stepped.handleNodeEvent(nodes).enteredId));
            steppedWalk.push_back(stepped.childSelector.nodeState.get(NodeStateSlot::Count, NodeInfo::Id { 1 }));
            peekedWalk.push_back(visitedId(peekedStep.enteredId));
            peekedWalk .push_back(peeked.childSelector.nodeState.get(NodeStateSlot::Count, NodeInfo::Id { 1 }));

            if (peekedTarget != nullptr) {
                CHECK(peekedTarget->nodeID == peekedStep.enteredId);
            }
        }

        CHECK(peekedWalk == steppedWalk);
    }
}

TEST_CASE("a scripted advance receives the number of steps to take", "[traversal][script]")
{
    const std::shared_ptr<ScriptProgram> script = compileProgram(scriptWith(
        "function Traversal.advance(self, numSteps)\n"
        "    local at = current\n"
        "    for taken = 1, numSteps do\n"
        "        local next = nil\n"
        "        for _, child in children(at) do\n"
        "            if child ~= nil then next = child break end\n"
        "        end\n"
        "        if next == nil then return nil end\n"
        "        at = next\n"
        "    end\n"
        "    return at\n"
        "end\n"));

    const GraphSnapshot::NodeMap nodes = makeMap({
        makeNode(1, std::nullopt, NodeInfo::Kind::Root, 1, { 2 }),
        makeNode(2, 1, NodeInfo::Kind::Node,     1, { 3 }),
        makeNode(3, 2, NodeInfo::Kind::Node,     1, {})
    });

    std::int64_t safepoints = 0;

    NodeRowSlab rows(ownRowCapacity);

    TraversalLogic logic;

    logic.childSelector.nodeState.bind(rows, 0);

    logic.reset(NodeInfo::Id { 1 }, TraversalInfo::Settings {});
    logic.script           = script.get();
    logic.scriptSafepoints = &safepoints;
    logic.begin(nodes, NodeInfo::Id { 1 }, 0);

    CHECK(logic.handleNodeEvent(nodes, 2).enteredId == NodeInfo::Id { 3 });
    CHECK(logic.handleNodeEvent(nodes, 1).kind == TraversalLogic::StepResult::Kind::LoopedToRoot);
}

TEST_CASE("a script whose advance returns nil sends the walker back to its root", "[traversal][script]")
{
    const std::shared_ptr<ScriptProgram> script = compileProgram(scriptWith("function Traversal.advance(self, numSteps) return nil end\n"));

    const VisitedIds expected { 1, 1, 1, 1 };

    CHECK(walkPrimary(chainShape(), 1, 3, script.get()) == expected);
}

TEST_CASE("a scripted advance never lands on an alternative, and alternatives still rotate", "[traversal][script]")
{
    const std::shared_ptr<ScriptProgram> script = compileProgram(scriptWith(
        "function Traversal.advance(self, numSteps)\n"
        "    current.count += 1\n"
        "    for _, child in children(current) do\n"
        "        if child ~= nil then return child end\n"
        "    end\n"
        "    return nil\n"
        "end\n"));

    GraphSnapshot::Node host        = makeNode(2, 1, NodeInfo::Kind::Node, 1, { 10, 3 });
    GraphSnapshot::Node alternative = makeNode(10, 2, NodeInfo::Kind::Alternative, 1, {});

    host.alternativeRootId = NodeInfo::Id { 10 };
    alternative.alternativeRootId = NodeInfo::Id { 10 };

    const GraphSnapshot::NodeMap nodes = makeMap({
        makeNode(1, std::nullopt, NodeInfo::Kind::Root, 1, { 2 }),
        host,
        makeNode(3, 2, NodeInfo::Kind::Node,     1, {}),
        alternative
    });

    std::int64_t safepoints = 0;

    NodeRowSlab rows(ownRowCapacity);

    TraversalLogic logic;

    bool alternativeVoiced = false;

    logic.childSelector.nodeState.bind(rows, 0);

    logic.reset(NodeInfo::Id { 1 }, TraversalInfo::Settings {});
    logic.script           = script.get();
    logic.scriptSafepoints = &safepoints;
    logic.begin(nodes, NodeInfo::Id { 1 }, 0);

    for (int step = 0; step < 24; ++step) {
        const TraversalLogic::StepResult result = logic.handleNodeEvent(nodes);

        CHECK(result.enteredId != NodeInfo::Id { 10 });

        if (result.enteredAlternativeId == NodeInfo::Id { 10 }) {
            alternativeVoiced = true;
        }
    }

    CHECK(alternativeVoiced);
}
