module SequenceTree.CoreTestSupport;

import SequenceTree.Core;
import std;

std::optional<int> visitedId(std::optional<NodeInfo::Id> nodeId)
{
    if (! nodeId.has_value()) {
        return std::nullopt;
    }

    return std::to_underlying(*nodeId);
}

VisitedIds walkPrimary(const GraphSnapshot::NodeMap& nodes, int rootId, int steps, ScriptProgram* script)
{
    const NodeInfo::Id root { rootId };

    std::int64_t safepoints = 0;

    NodeRowSlab rows(ownRowCapacity);

    TraversalLogic logic;

    logic.childSelector.nodeState.bind(rows, 0);

    logic.reset(root, TraversalInfo::Settings {});

    logic.script           = script;
    logic.scriptSafepoints = &safepoints;
    logic.begin(nodes, root, 0);

    VisitedIds visited { visitedId(logic.primary.target) };

    if (logic.primary.alternativeTarget.has_value()) {
        visited.push_back(visitedId(logic.primary.alternativeTarget));
    }

    for (int step = 0; step < steps; ++step) {
        const TraversalLogic::StepResult result = logic.handleNodeEvent(nodes);

        visited.push_back(visitedId(result.enteredId));

        if (result.enteredAlternativeId.has_value()) {
            visited.push_back(visitedId(result.enteredAlternativeId));
        }
    }

    return visited;
}

VisitedIds walkModulator(const GraphSnapshot::NodeMap& nodes, int modulatorRootId, int steps, ScriptProgram* script)
{
    const NodeInfo::Id hostId {};
    const NodeInfo::Id modulatorRoot { modulatorRootId };

    std::int64_t safepoints = 0;

    NodeRowSlab rows(ownRowCapacity);

    TraversalLogic logic;

    logic.childSelector.nodeState.bind(rows, 0);

    logic.reset(hostId, TraversalInfo::Settings {});
    logic.script           = script;
    logic.scriptSafepoints = &safepoints;

    logic.mod.activate(modulatorRoot, hostId);

    logic.childSelector.advanceAlternative(nodes, logic.mod.walker, Walk::Modulator, modulatorRoot);

    VisitedIds visited { visitedId(logic.mod.walker.target) };

    if (logic.mod.walker.alternativeTarget.has_value()) {
        visited.push_back(visitedId(logic.mod.walker.alternativeTarget));
    }

    for (int step = 0; step < steps; ++step) {
        static_cast<void>(logic.decideNextModulator(nodes));

        logic.mod.step();

        logic.childSelector.advanceAlternative(nodes, logic.mod.walker, Walk::Modulator, logic.mod.walker.target);

        visited.push_back(visitedId(logic.mod.walker.target));

        if (logic.mod.walker.alternativeTarget.has_value()) {
            visited.push_back(visitedId(logic.mod.walker.alternativeTarget));
        }
    }

    return visited;
}

VisitedIds walkPreview(const GraphSnapshot::NodeMap& nodes, int startId, std::optional<int> alternativeId, int visitCount)
{
    const NodeInfo::Id start { startId };

    std::optional<NodeInfo::Id> alternative;

    NodeRowSlab rows(ownRowCapacity);

    TraversalLogic logic;

    logic.childSelector.nodeState.bind(rows, 0);

    if (alternativeId.has_value()) {
        alternative = NodeInfo::Id { *alternativeId };
    }

    logic.reset(NodeInfo::Id { 1 }, TraversalInfo::Settings {});
    logic.mode              = TraversalMode::Preview;
    logic.previewVisitCount = visitCount;
    logic.beginPreview(nodes, start, alternative);

    while (logic.seeding.has_value()) {
        int visitsLeft = seedVisitsPerBlock;

        static_cast<void>(logic.continueSeeding(nodes, visitsLeft));
    }

    VisitedIds visited { visitedId(logic.primary.target) };

    if (logic.primary.alternativeTarget.has_value()) {
        visited.push_back(visitedId(logic.primary.alternativeTarget));
    }

    for (int step = 0; step < maxPreviewSteps && logic.shouldTraverse(); ++step) {
        const TraversalLogic::StepResult result = logic.handleNodeEvent(nodes);

        if (result.kind == TraversalLogic::StepResult::Kind::Ended) {
            break;
        }

        visited.push_back(visitedId(result.enteredId));

        if (result.enteredAlternativeId.has_value()) {
            visited.push_back(visitedId(result.enteredAlternativeId));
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
