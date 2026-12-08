#include <catch2/catch_test_macros.hpp>

#include "Core/Traversal/ScriptRun.h"
#include "Core/Traversal/TraversalLogic.h"
#include "Core/Script/ScriptCompiler.h"
#include "Support/TraversalShapes.h"
#include "Support/TraversalWalks.h"

#include <vector>

TEST_CASE("the default script leaves every walk to the built-in traversal", "[traversal][script]")
{
    const RTScript script = compileScript(defaultTraversalScriptSource());

    const int steps = 64;

    for (const GraphSnapshot::NodeMap& nodes : { chainShape(), countLimitShape(), switchCountShape(), subLoopShape(),
                                  triggerLimitShape(), weightedShape(), alternativeShape(1), alternativeShape(3),
                                  hostHoldWithAlternativeShape(), encapsulationShape(),
                                  stepIntoTreeShape(0), stepIntoTreeShape(2) }) {
        CHECK(walkPrimary(nodes, 1, steps, NativeTraversalRule::instance(), &script)
              == walkPrimary(nodes, 1, steps, NativeTraversalRule::instance()));
    }
}

TEST_CASE("an advance that counts and picks like the built-in rule walks the same sequence", "[traversal][script]")
{
    const RTScript script = compileScript(countingAdvanceSource);

    const int steps = 64;

    for (const GraphSnapshot::NodeMap& nodes : { chainShape(), countLimitShape(), weightedShape() }) {
        CHECK(walkPrimary(nodes, 1, steps, NativeTraversalRule::instance(), &script)
              == walkPrimary(nodes, 1, steps, NativeTraversalRule::instance()));
    }
}

TEST_CASE("a scripted modulator walk unfolds the same sequence as a scripted node traversal", "[traversal][parity][script]")
{
    const RTScript script = compileScript(countingAdvanceSource);

    const int steps = 48;

    for (const GraphSnapshot::NodeMap& nodes : { chainShape(), countLimitShape() }) {
        CHECK(walkModulator(mirrorAsModulators(nodes), 1, steps, &script)
              == walkPrimary(nodes, 1, steps, NativeTraversalRule::instance(), &script));
    }
}

TEST_CASE("peeking with a scripted advance leaves the walk unchanged", "[traversal][script]")
{
    const RTScript script = compileScript(countingAdvanceSource);

    const int steps = 32;

    for (const GraphSnapshot::NodeMap& nodes : { countLimitShape(), weightedShape() }) {
        NodeRowSlab rows(ownRowCapacity);

        TraversalLogic stepped;
        TraversalLogic peeked;

        std::vector<int> steppedWalk;
        std::vector<int> peekedWalk;

        int owner = 0;

        for (TraversalLogic* logic : { &stepped, &peeked }) {
            logic->childSelector.nodeState.bind(rows, owner++);

            logic->reset(1, TraversalInfo::Settings {});
            logic->script = &script;
            logic->begin(nodes, 1, 0);
        }

        for (int step = 0; step < steps; ++step) {
            const GraphSnapshot::Node* const peekedTarget = peeked.peekNextTarget(nodes);

            const TraversalLogic::StepResult peekedStep = peeked.handleNodeEvent(nodes);

            steppedWalk.push_back(stepped.handleNodeEvent(nodes).enteredId);
            steppedWalk.push_back(stepped.childSelector.nodeState.get(NodeStateSlot::Count, 1));
            peekedWalk .push_back(peekedStep.enteredId);
            peekedWalk .push_back(peeked.childSelector.nodeState.get(NodeStateSlot::Count, 1));

            if (peekedTarget != nullptr) {
                CHECK(peekedTarget->nodeID == peekedStep.enteredId);
            }
        }

        CHECK(peekedWalk == steppedWalk);
    }
}

TEST_CASE("a scripted advance receives the number of steps to take", "[traversal][script]")
{
    const RTScript script = compileScript(
        "class Traversal : defaultTraversal {\n"
        "public:\n"
        "    Node advance(int numSteps) {\n"
        "        Node at = current;\n"
        "        int taken = 0;\n"
        "        while taken < numSteps {\n"
        "            Node next = none;\n"
        "            for child in at.children { if child.eligible { next = child; break; } }\n"
        "            if next == none { return none; }\n"
        "            at = next;\n"
        "            taken += 1;\n"
        "        }\n"
        "        return at;\n"
        "    }\n"
        "};\n");

    const GraphSnapshot::NodeMap nodes = makeMap({
        makeNode(1, 0, NodeInfo::Kind::Root, 1, { 2 }),
        makeNode(2, 1, NodeInfo::Kind::Node,     1, { 3 }),
        makeNode(3, 2, NodeInfo::Kind::Node,     1, {})
    });

    ScriptRunStack runs;

    NodeRowSlab rows(ownRowCapacity);

    TraversalLogic logic;

    logic.childSelector.nodeState.bind(rows, 0);

    logic.reset(1, TraversalInfo::Settings {});
    logic.script     = &script;
    logic.scriptRuns = &runs;
    logic.begin(nodes, 1, 0);

    CHECK(logic.handleNodeEvent(nodes, 2).enteredId == 3);
    CHECK(logic.handleNodeEvent(nodes, 1).kind == TraversalLogic::StepResult::Kind::LoopedToRoot);
}

TEST_CASE("a script whose advance returns none sends the walker back to its root", "[traversal][script]")
{
    const RTScript script = compileScript(
        "class Traversal : defaultTraversal { public: Node advance(int numSteps) { return none; } };");

    const std::vector<int> expected { 1, 1, 1, 1 };

    CHECK(walkPrimary(chainShape(), 1, 3, NativeTraversalRule::instance(), &script) == expected);
}

TEST_CASE("a scripted advance never lands on an alternative, and alternatives still rotate", "[traversal][script]")
{
    const RTScript script = compileScript(
        "class Traversal : defaultTraversal {\n"
        "public:\n"
        "    Node advance(int numSteps) {\n"
        "        current.count += 1;\n"
        "        for child in children { if child.eligible { return child; } }\n"
        "        return none;\n"
        "    }\n"
        "};\n");

    GraphSnapshot::Node host        = makeNode(2, 1, NodeInfo::Kind::Node, 1, { 10, 3 });
    GraphSnapshot::Node alternative = makeNode(10, 2, NodeInfo::Kind::Alternative, 1, {});

    host.alternativeRootId        = 10;
    alternative.alternativeRootId = 10;

    const GraphSnapshot::NodeMap nodes = makeMap({
        makeNode(1, 0, NodeInfo::Kind::Root, 1, { 2 }),
        host,
        makeNode(3, 2, NodeInfo::Kind::Node,     1, {}),
        alternative
    });

    ScriptRunStack runs;

    NodeRowSlab rows(ownRowCapacity);

    TraversalLogic logic;

    bool alternativeVoiced = false;

    logic.childSelector.nodeState.bind(rows, 0);

    logic.reset(1, TraversalInfo::Settings {});
    logic.script     = &script;
    logic.scriptRuns = &runs;
    logic.begin(nodes, 1, 0);

    for (int step = 0; step < 24; ++step) {
        const TraversalLogic::StepResult result = logic.handleNodeEvent(nodes);

        CHECK(result.enteredId != 10);

        if (result.enteredAlternativeId == 10) {
            alternativeVoiced = true;
        }
    }

    CHECK(alternativeVoiced);
}
