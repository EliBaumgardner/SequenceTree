#include "Support/TraversalWalks.h"
#include "Support/TraversalShapes.h"

#include <catch2/catch_test_macros.hpp>

#include "Core/Traversal/ScriptRun.h"
#include "Core/Traversal/TraversalLogic.h"
#include "Core/Traversal/TraversalPool.h"
#include "Core/Script/ScriptCompiler.h"

std::vector<int> walkPrimary(const GraphSnapshot::NodeMap& nodes, int rootId, int steps, ScriptProgram* script)
{
    std::int64_t safepoints = 0;

    NodeRowSlab rows(ownRowCapacity);

    TraversalLogic logic;

    logic.childSelector.nodeState.bind(rows, 0);

    logic.reset(rootId, TraversalInfo::Settings {});

    logic.script           = script;
    logic.scriptSafepoints = &safepoints;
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

std::vector<int> walkModulator(const GraphSnapshot::NodeMap& nodes, int modulatorRootId, int steps, ScriptProgram* script)
{
    const int hostId = 0;

    std::int64_t safepoints = 0;

    NodeRowSlab rows(ownRowCapacity);

    TraversalLogic logic;

    logic.childSelector.nodeState.bind(rows, 0);

    logic.reset(hostId, TraversalInfo::Settings {});
    logic.script           = script;
    logic.scriptSafepoints = &safepoints;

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

const char* const countingAdvanceSource =
    "local Traversal = {}\n"
    "\n"
    "local function takes(child)\n"
    "    return child ~= nil and current.count % child.limit == 0\n"
    "end\n"
    "\n"
    "function Traversal.advance(self, numSteps)\n"
    "    current.count += 1\n"
    "    local maxLimit = 0\n"
    "    for _, child in children(current) do\n"
    "        if takes(child) and child.limit > maxLimit then\n"
    "            maxLimit = child.limit\n"
    "        end\n"
    "    end\n"
    "    local totalWeight = 0\n"
    "    for _, child in children(current) do\n"
    "        if takes(child) and child.limit == maxLimit then\n"
    "            totalWeight += child.probability\n"
    "        end\n"
    "    end\n"
    "    if totalWeight <= 0 then return nil end\n"
    "    local pick = traversal.random % math.max(totalWeight, 100)\n"
    "    local running = 0\n"
    "    for _, child in children(current) do\n"
    "        if takes(child) and child.limit == maxLimit then\n"
    "            running += child.probability\n"
    "            if pick < running then return child end\n"
    "        end\n"
    "    end\n"
    "    return nil\n"
    "end\n"
    "\n"
    "return Traversal\n";
