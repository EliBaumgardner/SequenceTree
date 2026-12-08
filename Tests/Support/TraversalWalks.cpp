#include "Support/TraversalWalks.h"
#include "Support/TraversalShapes.h"

#include <catch2/catch_test_macros.hpp>

#include "Core/Traversal/ScriptRun.h"
#include "Core/Traversal/TraversalLogic.h"
#include "Core/Traversal/TraversalPool.h"
#include "Core/Script/ScriptCompiler.h"

std::vector<int> walkPrimary(const GraphSnapshot::NodeMap& nodes, int rootId, int steps, const TraversalRule& rule, const RTScript* script)
{
    ScriptRunStack runs;

    NodeRowSlab rows(ownRowCapacity);

    TraversalLogic logic;

    logic.childSelector.nodeState.bind(rows, 0);

    logic.reset(rootId, TraversalInfo::Settings {});

    logic.childSelector.rule = &rule;
    logic.script             = script;
    logic.scriptRuns         = &runs;
    logic.begin(nodes, rootId, 0);

    std::vector<int> visited { logic.primary.target };

    if (logic.primary.alternativeTarget != -1) {
        visited.push_back(logic.primary.alternativeTarget);
    }

    for (int step = 0; step < steps; ++step) {
        const TraversalLogic::StepResult result = logic.handleNodeEvent(nodes);

        visited.push_back(result.enteredId);

        if (result.enteredAlternativeId != -1) {
            visited.push_back(result.enteredAlternativeId);
        }
    }

    return visited;
}

std::vector<int> walkModulator(const GraphSnapshot::NodeMap& nodes, int modulatorRootId, int steps, const RTScript* script)
{
    const int hostId = 0;

    ScriptRunStack runs;

    NodeRowSlab rows(ownRowCapacity);

    TraversalLogic logic;

    logic.childSelector.nodeState.bind(rows, 0);

    logic.reset(hostId, TraversalInfo::Settings {});
    logic.script     = script;
    logic.scriptRuns = &runs;

    logic.mod.activate(modulatorRootId, hostId);

    logic.childSelector.advanceAlternative(nodes, logic.mod.walker, Walk::Modulator, modulatorRootId);

    std::vector<int> visited { logic.mod.walker.target };

    if (logic.mod.walker.alternativeTarget != -1) {
        visited.push_back(logic.mod.walker.alternativeTarget);
    }

    for (int step = 0; step < steps; ++step) {
        logic.decideNextModulator(nodes);

        logic.mod.step();

        logic.childSelector.advanceAlternative(nodes, logic.mod.walker, Walk::Modulator, logic.mod.walker.target);

        visited.push_back(logic.mod.walker.target);

        if (logic.mod.walker.alternativeTarget != -1) {
            visited.push_back(logic.mod.walker.alternativeTarget);
        }
    }

    return visited;
}

std::vector<int> walkPreview(const GraphSnapshot::NodeMap& nodes, int startId, int alternativeId, int visitCount)
{
    NodeRowSlab rows(ownRowCapacity);

    TraversalLogic logic;

    logic.childSelector.nodeState.bind(rows, 0);

    logic.reset(1, TraversalInfo::Settings {});
    logic.mode              = TraversalMode::Preview;
    logic.previewVisitCount = visitCount;
    logic.beginPreview(nodes, startId, alternativeId);

    std::vector<int> visited { logic.primary.target };

    if (logic.primary.alternativeTarget != -1) {
        visited.push_back(logic.primary.alternativeTarget);
    }

    for (int step = 0; step < maxPreviewSteps && logic.shouldTraverse(); ++step) {
        const TraversalLogic::StepResult result = logic.handleNodeEvent(nodes);

        if (result.kind == TraversalLogic::StepResult::Kind::Ended) {
            break;
        }

        visited.push_back(result.enteredId);

        if (result.enteredAlternativeId != -1) {
            visited.push_back(result.enteredAlternativeId);
        }
    }

    return visited;
}

RTScript compileScript(const char* source)
{
    ScriptCompileResult compiled = compileTraversalScript(source);

    REQUIRE(compiled.succeeded());

    return compiled.script;
}

const char* const countingAdvanceSource =
    "class Traversal : defaultTraversal {\n"
    "public:\n"
    "    Node advance(int numSteps) {\n"
    "        current.count += 1;\n"
    "        int maxLimit = 0;\n"
    "        for child in children {\n"
    "            if child.eligible and current.count % child.limit == 0 and child.limit > maxLimit {\n"
    "                maxLimit = child.limit;\n"
    "            }\n"
    "        }\n"
    "        int totalWeight = 0;\n"
    "        for child in children {\n"
    "            if child.eligible and current.count % child.limit == 0 and child.limit == maxLimit {\n"
    "                totalWeight += child.probability;\n"
    "            }\n"
    "        }\n"
    "        if totalWeight <= 0 { return none; }\n"
    "        int span = totalWeight;\n"
    "        if span < 100 { span = 100; }\n"
    "        int pick = traversal.random % span;\n"
    "        int running = 0;\n"
    "        for child in children {\n"
    "            if child.eligible and current.count % child.limit == 0 and child.limit == maxLimit {\n"
    "                running += child.probability;\n"
    "                if pick < running { return child; }\n"
    "            }\n"
    "        }\n"
    "        return none;\n"
    "    }\n"
    "};\n";
