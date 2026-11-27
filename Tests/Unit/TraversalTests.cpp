#include <catch2/catch_test_macros.hpp>

#include "Core/Traversal/ScriptRun.h"
#include "Core/Traversal/TraversalLogic.h"
#include "Core/Traversal/TraversalPool.h"
#include "Core/Script/ScriptCompiler.h"
#include "Core/Traversal/WeightedPick.h"

#include <algorithm>
#include <limits>
#include <vector>

static constexpr int ownRowCapacity = 1024;

static GraphSnapshot::Node makeNode(int id, int parentId, NodeInfo::Kind type, int countLimit, const std::vector<int>& childIds)
{
    GraphSnapshot::Node node;

    node.nodeID            = id;
    node.parentId          = parentId;
    node.nodeType          = type;
    node.countLimit        = countLimit;
    node.switchCountLimit  = 1;
    node.subLoopCountLimit = 1;

    for (int childId : childIds) {
        GraphSnapshot::Connection connection;
        connection.childId  = childId;
        connection.duration = 500;

        node.connections.push_back(connection);
    }

    return node;
}

static GraphSnapshot::NodeMap makeMap(const std::vector<GraphSnapshot::Node>& nodes)
{
    GraphSnapshot::NodeMap map { nodes };

    std::ranges::sort(map.sortedById, {}, &GraphSnapshot::Node::nodeID);

    return map;
}

static GraphSnapshot::NodeMap mirrorAsModulators(const GraphSnapshot::NodeMap& tree)
{
    GraphSnapshot::NodeMap mirror;

    for (const GraphSnapshot::Node& node : tree.sortedById) {
        GraphSnapshot::Node modulator = node;

        switch (node.nodeType) {
            case NodeInfo::Kind::Root:
                modulator.nodeType = NodeInfo::Kind::ModulatorRoot;
                break;

            case NodeInfo::Kind::Node:
                modulator.nodeType = NodeInfo::Kind::Modulator;
                break;

            case NodeInfo::Kind::Alternative:
                modulator.nodeType = NodeInfo::Kind::AlternativeModulator;
                break;

            default:
                break;
        }

        mirror.sortedById.push_back(modulator);
    }

    return mirror;
}

static std::vector<int> walkPrimary(const GraphSnapshot::NodeMap& nodes, int rootId, int steps, const TraversalRule& rule,
                                    const RTScript* script = nullptr)
{
    ScriptRunStack runs;

    NodeRowSlab    rows(ownRowCapacity);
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

static std::vector<int> walkModulator(const GraphSnapshot::NodeMap& nodes, int modulatorRootId, int steps,
                                      const RTScript* script = nullptr)
{
    const int hostId = 0;

    ScriptRunStack runs;

    NodeRowSlab    rows(ownRowCapacity);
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

static constexpr int maxPreviewSteps = 64;

static std::vector<int> walkPreview(const GraphSnapshot::NodeMap& nodes, int startId, int alternativeId, int visitCount)
{
    NodeRowSlab    rows(ownRowCapacity);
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

static GraphSnapshot::NodeMap chainShape()
{
    return makeMap({
        makeNode(1, 0, NodeInfo::Kind::Root, 1, { 2 }),
        makeNode(2, 1, NodeInfo::Kind::Node,     1, { 3 }),
        makeNode(3, 2, NodeInfo::Kind::Node,     1, {})
    });
}

static GraphSnapshot::NodeMap countLimitShape()
{
    return makeMap({
        makeNode(1, 0, NodeInfo::Kind::Root, 1, { 2, 3 }),
        makeNode(2, 1, NodeInfo::Kind::Node,     1, {}),
        makeNode(3, 1, NodeInfo::Kind::Node,     2, {})
    });
}

static GraphSnapshot::NodeMap switchCountShape()
{
    GraphSnapshot::Node held = makeNode(2, 1, NodeInfo::Kind::Node, 2, {});
    held.switchCountLimit = 3;

    return makeMap({
        makeNode(1, 0, NodeInfo::Kind::Root, 1, { 2, 3 }),
        held,
        makeNode(3, 1, NodeInfo::Kind::Node,     1, {})
    });
}

static GraphSnapshot::NodeMap subLoopShape()
{
    GraphSnapshot::Node loopEntry = makeNode(2, 1, NodeInfo::Kind::Node, 1, { 3 });
    loopEntry.subLoopCountLimit = 2;

    return makeMap({
        makeNode(1, 0, NodeInfo::Kind::Root, 1, { 2 }),
        loopEntry,
        makeNode(3, 2, NodeInfo::Kind::Node,     1, {})
    });
}

static GraphSnapshot::NodeMap subLoopWithAlternativeShape()
{
    GraphSnapshot::Node loopEntry = makeNode(2, 1, NodeInfo::Kind::Node, 1, { 3, 10 });
    loopEntry.subLoopCountLimit = 2;
    loopEntry.alternativeRootId = 10;

    GraphSnapshot::Node alternative = makeNode(10, 2, NodeInfo::Kind::Alternative, 1, {});
    alternative.alternativeRootId = 10;

    return makeMap({
        makeNode(1, 0, NodeInfo::Kind::Root, 1, { 2 }),
        loopEntry,
        makeNode(3, 2, NodeInfo::Kind::Node,     1, {}),
        alternative
    });
}

static GraphSnapshot::NodeMap triggerLimitShape()
{
    GraphSnapshot::Node spent = makeNode(2, 1, NodeInfo::Kind::Node, 1, {});
    spent.triggerLimit = 2;

    return makeMap({
        makeNode(1, 0, NodeInfo::Kind::Root, 1, { 2 }),
        spent
    });
}

static GraphSnapshot::NodeMap alternativeShape(int firstAlternativeSwitchLimit)
{
    GraphSnapshot::Node host = makeNode(2, 1, NodeInfo::Kind::Node, 1, { 10 });
    host.alternativeRootId = 10;

    GraphSnapshot::Node firstAlternative = makeNode(10, 2, NodeInfo::Kind::Alternative, 1, { 11 });
    firstAlternative.alternativeRootId = 10;
    firstAlternative.switchCountLimit  = firstAlternativeSwitchLimit;

    GraphSnapshot::Node secondAlternative = makeNode(11, 10, NodeInfo::Kind::Alternative, 1, {});
    secondAlternative.alternativeRootId = 10;

    return makeMap({
        makeNode(1, 0, NodeInfo::Kind::Root, 1, { 2 }),
        host,
        firstAlternative,
        secondAlternative
    });
}

static GraphSnapshot::NodeMap hostHoldWithAlternativeShape()
{
    GraphSnapshot::Node host = makeNode(2, 1, NodeInfo::Kind::Node, 1, { 3, 4, 10 });
    host.alternativeRootId = 10;

    GraphSnapshot::Node held = makeNode(3, 2, NodeInfo::Kind::Node, 2, {});
    held.switchCountLimit = 3;

    GraphSnapshot::Node alternative = makeNode(10, 2, NodeInfo::Kind::Alternative, 1, {});
    alternative.alternativeRootId = 10;

    return makeMap({
        makeNode(1, 0, NodeInfo::Kind::Root, 1, { 2 }),
        host,
        held,
        makeNode(4, 2, NodeInfo::Kind::Node,     1, {}),
        alternative
    });
}

static GraphSnapshot::NodeMap encapsulationShape()
{
    GraphSnapshot::Node entry = makeNode(2, 1, NodeInfo::Kind::Node, 1, { 3 });
    entry.encapsulationEntryId = 2;
    entry.subLoopCountLimit    = 2;

    GraphSnapshot::Node member = makeNode(3, 2, NodeInfo::Kind::Node, 1, { 4 });
    member.encapsulationEntryId = 2;

    return makeMap({
        makeNode(1, 0, NodeInfo::Kind::Root, 1, { 2 }),
        entry,
        member,
        makeNode(4, 3, NodeInfo::Kind::Node,     1, {})
    });
}

static GraphSnapshot::NodeMap stepIntoTreeShape(int foreignLoopLimit)
{
    GraphSnapshot::Node foreignRoot = makeNode(5, 2, NodeInfo::Kind::Root, 1, { 6 });
    foreignRoot.subLoopCountLimit = foreignLoopLimit;

    return makeMap({
        makeNode(1, 0, NodeInfo::Kind::Root, 1, { 2 }),
        makeNode(2, 1, NodeInfo::Kind::Node,     1, { 5 }),
        foreignRoot,
        makeNode(6, 5, NodeInfo::Kind::Node,     1, {})
    });
}

static GraphSnapshot::NodeMap alternativeShapeWithTreeJump(int jumpOwnerId, int foreignRootLimit)
{
    std::vector<GraphSnapshot::Node> withForeignTree = alternativeShape(1).sortedById;

    for (GraphSnapshot::Node& node : withForeignTree) {
        if (node.nodeID == jumpOwnerId) {
            GraphSnapshot::Connection jump;
            jump.childId    = 5;
            jump.duration   = 500;
            jump.isTreeJump = true;

            node.connections.push_back(jump);
        }
    }

    withForeignTree.push_back(makeNode(5, 0, NodeInfo::Kind::Root, foreignRootLimit, { 6 }));
    withForeignTree.push_back(makeNode(6, 5, NodeInfo::Kind::Node,     1,                {}));

    return makeMap(withForeignTree);
}

static const NodeInfo::KindTraits& traitsOf(NodeInfo::Kind kind)
{
    return NodeInfo::kindTraits[static_cast<int>(kind)];
}

TEST_CASE("the kind table answers each group question for every kind", "[traversal][kind]")
{
    using Kind = NodeInfo::Kind;

    const Kind playsNotes[]       = { Kind::Root, Kind::Node, Kind::Alternative };
    const Kind modulators[]       = { Kind::Modulator, Kind::ModulatorRoot, Kind::AlternativeModulator };
    const Kind alternatives[]     = { Kind::Alternative, Kind::AlternativeModulator };
    const Kind advanceable[]      = { Kind::Root, Kind::Node, Kind::Modulator };
    const Kind modulatorChildren[] = { Kind::Modulator, Kind::ModulatorRoot };
    const Kind audibleChildren[]  = { Kind::Root, Kind::Node };
    const Kind silent[]           = { Kind::ModulatorRoot, Kind::TraversalFlag };

    for (int index = 0; index < NodeInfo::kindCount; ++index) {
        const Kind kind = static_cast<Kind>(index);

        const NodeInfo::KindTraits& traits = traitsOf(kind);

        CHECK(traits.playsNotes       == std::ranges::contains(playsNotes, kind));
        CHECK(traits.isModulator      == std::ranges::contains(modulators, kind));
        CHECK(traits.isAlternative    == std::ranges::contains(alternatives, kind));
        CHECK(traits.isAdvanceable    == std::ranges::contains(advanceable, kind));
        CHECK(traits.isModulatorChild == std::ranges::contains(modulatorChildren, kind));
        CHECK(traits.isAudibleChild   == std::ranges::contains(audibleChildren, kind));
        CHECK(traits.isAudible        != std::ranges::contains(silent, kind));
    }
}

TEST_CASE("a chain plays in order and loops back to the root", "[traversal]")
{
    const std::vector<int> expected { 1, 2, 3, 1, 2, 3, 1 };

    CHECK(walkPrimary(chainShape(), 1, 6, NativeTraversalRule::instance()) == expected);
}

TEST_CASE("the largest count limit that divides the parent count wins", "[traversal]")
{
    const std::vector<int> expected { 1, 2, 1, 3, 1, 2, 1, 3 };

    CHECK(walkPrimary(countLimitShape(), 1, 7, NativeTraversalRule::instance()) == expected);
}

TEST_CASE("a switch count holds the parent on that child for that many visits", "[traversal]")
{
    const std::vector<int> expected { 1, 3, 1, 2, 1, 2, 1, 2, 1, 3, 1, 2 };

    CHECK(walkPrimary(switchCountShape(), 1, 11, NativeTraversalRule::instance()) == expected);
}

TEST_CASE("a sub loop replays its subtree before returning to the root", "[traversal]")
{
    const std::vector<int> expected { 1, 2, 3, 2, 3, 1, 2, 3, 2, 3, 1 };

    CHECK(walkPrimary(subLoopShape(), 1, 10, NativeTraversalRule::instance()) == expected);
}

TEST_CASE("a sub loop's repeats rotate the repeated node's alternatives", "[traversal]")
{
    const std::vector<int> expected { 1, 2, 3, 2, 10, 3, 1, 2, 3, 2, 10, 3, 1 };

    CHECK(walkPrimary(subLoopWithAlternativeShape(), 1, 10, NativeTraversalRule::instance()) == expected);
}

TEST_CASE("a spent trigger limit makes the child ineligible", "[traversal]")
{
    const std::vector<int> expected { 1, 2, 1, 2, 1, 1, 1 };

    CHECK(walkPrimary(triggerLimitShape(), 1, 6, NativeTraversalRule::instance()) == expected);
}

TEST_CASE("the peeked target is the node the walk enters next", "[traversal]")
{
    GraphSnapshot::Node heldOnSecondCount = makeNode(2, 1, NodeInfo::Kind::Node, 2, {});
    heldOnSecondCount.switchCountLimit = 3;

    const GraphSnapshot::NodeMap countGap = makeMap({
        makeNode(1, 0, NodeInfo::Kind::Root, 1, { 2, 3 }),
        heldOnSecondCount,
        makeNode(3, 1, NodeInfo::Kind::Node,     3, {})
    });

    const int steps = 64;

    for (const GraphSnapshot::NodeMap& nodes : { countGap, switchCountShape(), hostHoldWithAlternativeShape(), alternativeShape(3), encapsulationShape() }) {
        NodeRowSlab    rows(ownRowCapacity);
        TraversalLogic logic;

        logic.childSelector.nodeState.bind(rows, 0);
        logic.reset(1, TraversalInfo::Settings {});
        logic.begin(nodes, 1, 0);

        std::vector<int> peekedTargets;
        std::vector<int> enteredTargets;

        for (int step = 0; step < steps; ++step) {
            const GraphSnapshot::Node* const peeked = logic.peekNextTarget(nodes);

            const TraversalLogic::StepResult result = logic.handleNodeEvent(nodes);

            if (result.kind != TraversalLogic::StepResult::Kind::Advanced) {
                continue;
            }

            int peekedId = -1;

            if (peeked != nullptr) {
                peekedId = peeked->nodeID;
            }

            peekedTargets.push_back(peekedId);
            enteredTargets.push_back(result.enteredId);
        }

        CHECK(peekedTargets == enteredTargets);
    }
}

TEST_CASE("peeking at the next target leaves the walk unchanged", "[traversal]")
{
    GraphSnapshot::Node heldOnSecondCount = makeNode(2, 1, NodeInfo::Kind::Node, 2, {});
    heldOnSecondCount.switchCountLimit = 3;

    const GraphSnapshot::NodeMap countGap = makeMap({
        makeNode(1, 0, NodeInfo::Kind::Root, 1, { 2, 3 }),
        heldOnSecondCount,
        makeNode(3, 1, NodeInfo::Kind::Node,     3, {})
    });

    GraphSnapshot::Node heldOnTie = makeNode(2, 1, NodeInfo::Kind::Node, 1, {});
    heldOnTie.switchCountLimit = 3;

    const GraphSnapshot::NodeMap tiedLimits = makeMap({
        makeNode(1, 0, NodeInfo::Kind::Root, 1, { 2, 3 }),
        heldOnTie,
        makeNode(3, 1, NodeInfo::Kind::Node,     1, {})
    });

    const int steps = 64;

    for (const GraphSnapshot::NodeMap& nodes : { countGap, tiedLimits, switchCountShape(),
                                  alternativeShapeWithTreeJump(10, 1), alternativeShapeWithTreeJump(2, 2) }) {
        NodeRowSlab    rows(ownRowCapacity);
        TraversalLogic stepped;
        TraversalLogic peeked;

        int owner = 0;

        for (TraversalLogic* logic : { &stepped, &peeked }) {
            logic->childSelector.nodeState.bind(rows, owner++);
            logic->reset(1, TraversalInfo::Settings {});
            logic->begin(nodes, 1, 0);
        }

        std::vector<int> steppedWalk;
        std::vector<int> peekedWalk;

        for (int step = 0; step < steps; ++step) {
            peeked.peekNextTarget(nodes);

            steppedWalk.push_back(stepped.handleNodeEvent(nodes).enteredId);
            steppedWalk.push_back(stepped.childSelector.nodeState.get(NodeStateSlot::Count, 1));

            peekedWalk.push_back(peeked.handleNodeEvent(nodes).enteredId);
            peekedWalk.push_back(peeked.childSelector.nodeState.get(NodeStateSlot::Count, 1));
        }

        CHECK(peekedWalk == steppedWalk);
    }
}

TEST_CASE("zero duration and disabled arrows are never taken", "[traversal]")
{
    GraphSnapshot::Node root = makeNode(1, 0, NodeInfo::Kind::Root, 1, { 2, 3, 4 });

    root.connections[0].duration = 0;
    root.connections[1].disabledTraversals.push_back(TraversalInfo::Key {});

    const GraphSnapshot::NodeMap nodes = makeMap({
        root,
        makeNode(2, 1, NodeInfo::Kind::Node, 1, {}),
        makeNode(3, 1, NodeInfo::Kind::Node, 1, {}),
        makeNode(4, 1, NodeInfo::Kind::Node, 1, {})
    });

    const std::vector<int> expected { 1, 4, 1, 4, 1 };

    CHECK(walkPrimary(nodes, 1, 4, NativeTraversalRule::instance()) == expected);
}

TEST_CASE("the graph loop limit ends the traversal", "[traversal]")
{
    const GraphSnapshot::NodeMap nodes = makeMap({
        makeNode(1, 0, NodeInfo::Kind::Root, 1, { 2 }),
        makeNode(2, 1, NodeInfo::Kind::Node,     1, {})
    });

    NodeRowSlab    rows(ownRowCapacity);
    TraversalLogic logic;

    logic.childSelector.nodeState.bind(rows, 0);
    logic.reset(1, TraversalInfo::Settings {});
    logic.begin(nodes, 1, 2);

    using Kind = TraversalLogic::StepResult::Kind;

    const std::vector<Kind> expected { Kind::Advanced, Kind::LoopedToRoot, Kind::Advanced, Kind::Ended, Kind::Ended };

    std::vector<Kind> kinds;

    for (std::size_t step = 0; step < expected.size(); ++step) {
        kinds.push_back(logic.handleNodeEvent(nodes).kind);
    }

    CHECK(kinds == expected);
    CHECK_FALSE(logic.shouldTraverse());
}

TEST_CASE("alternatives rotate from the host through each alternative and back", "[traversal]")
{
    const std::vector<int> expected { 1, 2, 1, 2, 10, 1, 2, 11, 1, 2, 1, 2, 10, 1, 2, 11, 1 };

    CHECK(walkPrimary(alternativeShape(1), 1, 12, NativeTraversalRule::instance()) == expected);
}

TEST_CASE("an alternative's switch count holds only that alternative", "[traversal]")
{
    const std::vector<int> expected { 1, 2, 1, 2, 10, 1, 2, 10, 1, 2, 10, 1, 2, 11, 1, 2, 1, 2, 10, 1 };

    CHECK(walkPrimary(alternativeShape(3), 1, 14, NativeTraversalRule::instance()) == expected);
}

TEST_CASE("an alternative leaves its host's switch hold on its children intact", "[traversal]")
{
    const std::vector<int> expected { 1, 2, 4, 1, 2, 10, 3, 1, 2, 3, 1, 2, 10, 3, 1, 2, 4 };

    CHECK(walkPrimary(hostHoldWithAlternativeShape(), 1, 14, NativeTraversalRule::instance()) == expected);
}

TEST_CASE("an encapsulated group replays from its entry before leaving through its exit", "[traversal]")
{
    const std::vector<int> expected { 1, 2, 3, 2, 3, 4, 1, 2, 3, 2, 3, 4, 1 };

    CHECK(walkPrimary(encapsulationShape(), 1, 12, NativeTraversalRule::instance()) == expected);
}

TEST_CASE("a stepped into tree loops as many times as its loop limit, then returns home", "[traversal]")
{
    SECTION("loop limit 1 passes through once") {
        const std::vector<int> expected { 1, 2, 5, 6, 1, 2, 5, 6, 1 };

        CHECK(walkPrimary(stepIntoTreeShape(1), 1, 8, NativeTraversalRule::instance()) == expected);
    }

    SECTION("loop limit 2 loops twice") {
        const std::vector<int> expected { 1, 2, 5, 6, 5, 6, 1, 2, 5, 6, 5, 6, 1 };

        CHECK(walkPrimary(stepIntoTreeShape(2), 1, 12, NativeTraversalRule::instance()) == expected);
    }

    SECTION("loop limit 0 never returns home") {
        const std::vector<int> expected { 1, 2, 5, 6, 5, 6, 5, 6, 5, 6, 5 };

        CHECK(walkPrimary(stepIntoTreeShape(0), 1, 10, NativeTraversalRule::instance()) == expected);
    }
}

TEST_CASE("a traversal arrow relocates the walker onto the other tree for good", "[traversal]")
{
    GraphSnapshot::Node leaving = makeNode(2, 1, NodeInfo::Kind::Node, 1, { 5 });
    leaving.connections[0].isTreeJump = true;

    const GraphSnapshot::NodeMap nodes = makeMap({
        makeNode(1, 0, NodeInfo::Kind::Root, 1, { 2 }),
        leaving,
        makeNode(5, 0, NodeInfo::Kind::Root, 2, { 6 }),
        makeNode(6, 5, NodeInfo::Kind::Node,     1, {})
    });

    const std::vector<int> expected { 1, 2, 1, 2, 5, 6, 5, 6, 5 };

    CHECK(walkPrimary(nodes, 1, 8, NativeTraversalRule::instance()) == expected);

    NodeRowSlab    rows(ownRowCapacity);
    TraversalLogic logic;

    logic.childSelector.nodeState.bind(rows, 0);
    logic.reset(1, TraversalInfo::Settings {});
    logic.begin(nodes, 1, 0);

    TraversalLogic::StepResult jump;

    for (int step = 0; step < 4; ++step) {
        jump = logic.handleNodeEvent(nodes);
    }

    CHECK(jump.kind == TraversalLogic::StepResult::Kind::JumpedToTree);
    CHECK(jump.jumpedFromRootId == 1);
    CHECK(jump.enteredId == 5);
    CHECK(logic.rootId == 5);
}

TEST_CASE("a traversal arrow on the voiced alternative relocates the walker", "[traversal]")
{
    const std::vector<int> expected { 1, 2, 1, 2, 10, 5, 6, 5, 6, 5, 6, 5 };

    CHECK(walkPrimary(alternativeShapeWithTreeJump(10, 1), 1, 10, NativeTraversalRule::instance()) == expected);
}

TEST_CASE("a host's traversal arrow waits while one of its alternatives is voiced", "[traversal]")
{
    const std::vector<int> expected { 1, 2, 1, 2, 10, 1, 2, 11, 1, 2, 5, 6, 5 };

    CHECK(walkPrimary(alternativeShapeWithTreeJump(2, 2), 1, 10, NativeTraversalRule::instance()) == expected);
}

TEST_CASE("a cross root tree connection fires on its count limit and holds for its switch count", "[traversal]")
{
    GraphSnapshot::Node host = makeNode(1, 0, NodeInfo::Kind::Root, 1, { 5, 7 });
    host.connections[0].isCrossRoot = true;
    host.connections[1].isCrossRoot = true;
    host.connections[1].disabledTraversals.push_back(TraversalInfo::Key {});

    GraphSnapshot::Node foreignRoot = makeNode(5, 0, NodeInfo::Kind::Root, 2, {});
    foreignRoot.switchCountLimit = 3;

    const GraphSnapshot::NodeMap nodes = makeMap({
        host,
        foreignRoot,
        makeNode(7, 0, NodeInfo::Kind::Root, 1, {})
    });

    NodeRowSlab    rows(ownRowCapacity);
    TraversalLogic logic;

    logic.childSelector.nodeState.bind(rows, 0);
    logic.reset(1, TraversalInfo::Settings {});
    logic.begin(nodes, 1, 0);

    std::vector<int> spawned;
    std::vector<int> spawnedPerVisit;

    spawned.reserve(TraversalLogic::maxCrossTreeTargets);

    for (int visit = 0; visit < 8; ++visit) {
        logic.advanceCrossTreeCounts(nodes, spawned);

        const int spawnedThisVisit = static_cast<int>(spawned.size());

        spawnedPerVisit.push_back(spawnedThisVisit);

        if (!spawned.empty()) {
            CHECK(spawned.front() == 5);
        }
    }

    const std::vector<int> expected { 0, 1, 1, 1, 0, 1, 1, 1 };

    CHECK(spawnedPerVisit == expected);

    const std::vector<int> neverEntered { 1, 1, 1, 1 };

    CHECK(walkPrimary(nodes, 1, 3, NativeTraversalRule::instance()) == neverEntered);
}

TEST_CASE("a modulator root starts on its count limit, and an unsynced one is not restarted mid walk", "[traversal]")
{
    GraphSnapshot::Node host = makeNode(1, 0, NodeInfo::Kind::Root, 1, { 20 });

    const GraphSnapshot::NodeMap synced = makeMap({
        host,
        makeNode(20, 1, NodeInfo::Kind::ModulatorRoot, 2, {})
    });

    host.connections[0].isSynced = false;

    const GraphSnapshot::NodeMap unsynced = makeMap({
        host,
        makeNode(20, 1, NodeInfo::Kind::ModulatorRoot, 2, {})
    });

    host.connections[0].disabledTraversals.push_back(TraversalInfo::Key {});

    const GraphSnapshot::NodeMap disabled = makeMap({
        host,
        makeNode(20, 1, NodeInfo::Kind::ModulatorRoot, 2, {})
    });

    NodeRowSlab    rows(ownRowCapacity);
    TraversalLogic logic;

    logic.childSelector.nodeState.bind(rows, 0);
    logic.reset(1, TraversalInfo::Settings {});

    CHECK(logic.mod.findActiveModulatorRoot(synced, logic.childSelector, 1) == -1);

    logic.childSelector.nodeState.set(NodeStateSlot::Count, 1, 1);

    CHECK(logic.mod.findActiveModulatorRoot(synced, logic.childSelector,   1) == 20);
    CHECK(logic.mod.findActiveModulatorRoot(unsynced, logic.childSelector, 1) == 20);
    CHECK(logic.mod.findActiveModulatorRoot(disabled, logic.childSelector, 1) == -1);

    logic.mod.activate(20, 1);

    CHECK(logic.mod.findActiveModulatorRoot(synced, logic.childSelector,   1) == 20);
    CHECK(logic.mod.findActiveModulatorRoot(unsynced, logic.childSelector, 1) == -1);
}

TEST_CASE("the modulator walk starts on its host, steps under it and stops outside it", "[traversal]")
{
    const GraphSnapshot::Node host       = makeNode(1, 0, NodeInfo::Kind::Root, 1, { 2, 20 });
    const GraphSnapshot::Node descendant = makeNode(2, 1, NodeInfo::Kind::Node, 1, {});
    const GraphSnapshot::Node outside    = makeNode(3, 0, NodeInfo::Kind::Node, 1, {});

    const GraphSnapshot::NodeMap nodes = makeMap({
        host,
        descendant,
        outside,
        makeNode(20, 1, NodeInfo::Kind::ModulatorRoot, 1, { 21 }),
        makeNode(21, 20, NodeInfo::Kind::Modulator, 1, {})
    });

    NodeRowSlab    rows(ownRowCapacity);
    TraversalLogic logic;

    logic.childSelector.nodeState.bind(rows, 0);

    logic.reset(1, TraversalInfo::Settings {});

    CHECK(logic.mod.followMainWalk(nodes, logic.childSelector, host, false) == ModulatorWalk::Change::Started);
    CHECK(logic.mod.walker.target == 20);
    CHECK(logic.mod.gate.hostId == 1);

    logic.decideNextModulator(nodes);

    CHECK(logic.mod.followMainWalk(nodes, logic.childSelector, descendant, false) == ModulatorWalk::Change::Advanced);
    CHECK(logic.mod.walker.target == 21);
    CHECK(logic.mod.followMainWalk(nodes, logic.childSelector, outside, false) == ModulatorWalk::Change::Stopped);
    CHECK(! logic.mod.isActive());
}

TEST_CASE("the largest dangling arrow limit that divides the count wins", "[traversal]")
{
    GraphSnapshot::Node node;

    node.danglingArrows.push_back({ 500, 1, {} });
    node.danglingArrows.push_back({ 500, 2, {} });
    node.danglingArrows.push_back({ 0,   4, {} });
    node.danglingArrows.push_back({ 500, 3, { TraversalInfo::Key {} } });

    const TraversalRule& rule = NativeTraversalRule::instance();

    CHECK(rule.selectDanglingArrow(node, 1, TraversalInfo::Key {}) == 0);
    CHECK(rule.selectDanglingArrow(node, 2, TraversalInfo::Key {}) == 1);
    CHECK(rule.selectDanglingArrow(node, 3, TraversalInfo::Key {}) == 0);
    CHECK(rule.selectDanglingArrow(node, 4, TraversalInfo::Key {}) == 1);
    CHECK(rule.selectDanglingArrow(node, 3, TraversalInfo::Key { 1, 0 }) == 3);
}

TEST_CASE("a modulator walk unfolds the same sequence as a node traversal", "[traversal][parity]")
{
    const int steps = 24;

    SECTION("chain") {
        CHECK(walkModulator(mirrorAsModulators(chainShape()), 1, steps)
              == walkPrimary(chainShape(), 1, steps, NativeTraversalRule::instance()));
    }

    SECTION("count limits") {
        CHECK(walkModulator(mirrorAsModulators(countLimitShape()), 1, steps)
              == walkPrimary(countLimitShape(), 1, steps, NativeTraversalRule::instance()));
    }

    SECTION("switch count") {
        CHECK(walkModulator(mirrorAsModulators(switchCountShape()), 1, steps)
              == walkPrimary(switchCountShape(), 1, steps, NativeTraversalRule::instance()));
    }

    SECTION("sub loop") {
        CHECK(walkModulator(mirrorAsModulators(subLoopShape()), 1, steps)
              == walkPrimary(subLoopShape(), 1, steps, NativeTraversalRule::instance()));
    }

    SECTION("sub loop with an alternative") {
        CHECK(walkModulator(mirrorAsModulators(subLoopWithAlternativeShape()), 1, steps)
              == walkPrimary(subLoopWithAlternativeShape(), 1, steps, NativeTraversalRule::instance()));
    }

    SECTION("trigger limit") {
        CHECK(walkModulator(mirrorAsModulators(triggerLimitShape()), 1, steps)
              == walkPrimary(triggerLimitShape(), 1, steps, NativeTraversalRule::instance()));
    }

    SECTION("alternatives") {
        CHECK(walkModulator(mirrorAsModulators(alternativeShape(1)), 1, steps)
              == walkPrimary(alternativeShape(1), 1, steps, NativeTraversalRule::instance()));
    }

    SECTION("held alternatives") {
        CHECK(walkModulator(mirrorAsModulators(alternativeShape(3)), 1, steps)
              == walkPrimary(alternativeShape(3), 1, steps, NativeTraversalRule::instance()));
    }

    SECTION("host hold beside an alternative") {
        CHECK(walkModulator(mirrorAsModulators(hostHoldWithAlternativeShape()), 1, steps)
              == walkPrimary(hostHoldWithAlternativeShape(), 1, steps, NativeTraversalRule::instance()));
    }

    SECTION("encapsulation") {
        CHECK(walkModulator(mirrorAsModulators(encapsulationShape()), 1, steps)
              == walkPrimary(encapsulationShape(), 1, steps, NativeTraversalRule::instance()));
    }

    SECTION("encapsulation entered from the root") {
        GraphSnapshot::Node entryRoot = makeNode(1, 0, NodeInfo::Kind::Root, 1, { 2 });
        entryRoot.encapsulationEntryId = 1;
        entryRoot.subLoopCountLimit    = 2;

        GraphSnapshot::Node member = makeNode(2, 1, NodeInfo::Kind::Node, 1, { 3 });
        member.encapsulationEntryId = 1;

        const GraphSnapshot::NodeMap nodes = makeMap({ entryRoot, member, makeNode(3, 2, NodeInfo::Kind::Node, 1, {}) });

        CHECK(walkModulator(mirrorAsModulators(nodes), 1, steps)
              == walkPrimary(nodes, 1, steps, NativeTraversalRule::instance()));
    }

    SECTION("stepping into a tree") {
        for (int foreignLoopLimit : { 0, 1, 2 }) {
            CHECK(walkModulator(mirrorAsModulators(stepIntoTreeShape(foreignLoopLimit)), 1, steps)
                  == walkPrimary(stepIntoTreeShape(foreignLoopLimit), 1, steps, NativeTraversalRule::instance()));
        }
    }
}

static RTScript compileScript(const char* source)
{
    ScriptCompileResult compiled = compileTraversalScript(source);

    REQUIRE(compiled.succeeded());

    return compiled.script;
}

static const char* const countingAdvanceSource =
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

static GraphSnapshot::NodeMap weightedShape()
{
    GraphSnapshot::Node weightedRoot = makeNode(1, 0, NodeInfo::Kind::Root, 1, { 2, 3 });

    GraphSnapshot::Node heavy = makeNode(2, 1, NodeInfo::Kind::Node, 1, {});
    GraphSnapshot::Node light = makeNode(3, 1, NodeInfo::Kind::Node, 1, {});

    heavy.probability = 70;
    light.probability = 30;

    return makeMap({ weightedRoot, heavy, light });
}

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
        NodeRowSlab    rows(ownRowCapacity);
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

            peekedWalk.push_back(peekedStep.enteredId);
            peekedWalk.push_back(peeked.childSelector.nodeState.get(NodeStateSlot::Count, 1));

            if (peekedTarget != nullptr) {
                CHECK(peekedTarget->nodeID == peekedStep.enteredId);
            }
        }

        CHECK(peekedWalk == steppedWalk);
    }
}

TEST_CASE("advancing two steps skips the node in between without counting it", "[traversal]")
{
    const GraphSnapshot::NodeMap nodes = makeMap({
        makeNode(1, 0, NodeInfo::Kind::Root, 1, { 2 }),
        makeNode(2, 1, NodeInfo::Kind::Node,     1, { 3 }),
        makeNode(3, 2, NodeInfo::Kind::Node,     1, { 4 }),
        makeNode(4, 3, NodeInfo::Kind::Node,     1, {})
    });

    NodeRowSlab    rows(ownRowCapacity);
    TraversalLogic logic;

    logic.childSelector.nodeState.bind(rows, 0);
    logic.reset(1, TraversalInfo::Settings {});
    logic.begin(nodes, 1, 0);

    const TraversalLogic::StepResult skipped = logic.handleNodeEvent(nodes, 2);

    CHECK(skipped.leftId == 1);
    CHECK(skipped.enteredId == 3);
    CHECK(logic.childSelector.nodeState.get(NodeStateSlot::Count, 1) == 1);
    CHECK(logic.childSelector.nodeState.get(NodeStateSlot::Count, 2) == 0);
    CHECK(logic.handleNodeEvent(nodes).enteredId == 4);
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

    NodeRowSlab    rows(ownRowCapacity);
    TraversalLogic logic;

    logic.childSelector.nodeState.bind(rows, 0);
    logic.reset(1, TraversalInfo::Settings {});
    logic.script     = &script;
    logic.scriptRuns = &runs;
    logic.begin(nodes, 1, 0);

    CHECK(logic.handleNodeEvent(nodes, 2).enteredId == 3);
    CHECK(logic.handleNodeEvent(nodes, 1).kind == TraversalLogic::StepResult::Kind::LoopedToRoot);
}

TEST_CASE("node ids past the state table size walk like small ones", "[traversal][parity]")
{
    const int steps  = 24;
    const int offset = 5000;

    GraphSnapshot::NodeMap shifted;

    for (const GraphSnapshot::Node& node : switchCountShape().sortedById) {
        GraphSnapshot::Node moved = node;

        moved.nodeID = moved.nodeID + offset;

        if (moved.nodeType != NodeInfo::Kind::Root) {
            moved.parentId = moved.parentId + offset;
        }

        for (GraphSnapshot::Connection& connection : moved.connections) {
            connection.childId = connection.childId + offset;
        }

        shifted.sortedById.push_back(moved);
    }

    std::vector<int> expected = walkPrimary(switchCountShape(), 1, steps, NativeTraversalRule::instance());

    for (int& id : expected) {
        id = id + offset;
    }

    CHECK(walkPrimary(shifted, 1 + offset, steps, NativeTraversalRule::instance()) == expected);
    CHECK(walkModulator(mirrorAsModulators(shifted), 1 + offset, steps) == expected);
}

TEST_CASE("every row of the state table holds its own value when the ids are far apart and every row is taken", "[state]")
{
    NodeRowSlab    rows(ownRowCapacity);
    NodeStateTable table;
    table.bind(rows, 0);

    const int spreadStride = ownRowCapacity * NodeRowSlab::bucketsPerRow;

    for (int row = 0; row < ownRowCapacity; ++row) {
        const int nodeId = row * spreadStride;
        const int count  = row + 1;

        table.set(NodeStateSlot::Count, nodeId, count);
        table.set(NodeStateSlot::LastNode, nodeId, row);
    }

    int mismatches = 0;

    for (int row = 0; row < ownRowCapacity; ++row) {
        if (table.get(NodeStateSlot::Count, row * spreadStride) != row + 1
            || table.get(NodeStateSlot::LastNode, row * spreadStride) != row
            || table.get(NodeStateSlot::Trigger, row * spreadStride) != 0) {
            mismatches = mismatches + 1;
        }
    }

    CHECK(mismatches == 0);
    CHECK(table.get(NodeStateSlot::Count, 1) == 0);
}

TEST_CASE("clearing the state table restores every default and frees every row", "[state]")
{
    NodeRowSlab    rows(ownRowCapacity);
    NodeStateTable table;
    table.bind(rows, 0);

    for (int nodeId = 0; nodeId < ownRowCapacity; ++nodeId) {
        table.set(NodeStateSlot::Count, nodeId, 5);
        table.set(NodeStateSlot::ActiveAlternative, nodeId, 9);
    }

    table.clear();

    CHECK(table.get(NodeStateSlot::Count, 0) == 0);
    CHECK(table.get(NodeStateSlot::ActiveAlternative, 0) == -1);
    CHECK(table.get(NodeStateSlot::SwitchCandidate, 0) == -1);

    const int freshIdOffset = 100000;

    for (int nodeId = 0; nodeId < ownRowCapacity; ++nodeId) {
        const int freshNodeId = nodeId + freshIdOffset;

        table.increment(NodeStateSlot::Count, freshNodeId);
    }

    CHECK(table.get(NodeStateSlot::Count, freshIdOffset) == 1);
    CHECK(table.get(NodeStateSlot::Count, freshIdOffset + ownRowCapacity - 1) == 1);
    CHECK(table.get(NodeStateSlot::Count, 0) == 0);
}

TEST_CASE("an unprepared state table drops every write and reads defaults", "[state]")
{
    NodeStateTable table;

    table.set(NodeStateSlot::Count, 5, 3);
    table.ref(NodeStateSlot::CrossTree, 5) = 7;

    CHECK(table.increment(NodeStateSlot::Count, 5) == 0);
    CHECK(table.get(NodeStateSlot::Count, 5) == 0);
    CHECK(table.get(NodeStateSlot::CrossTree, 5) == 0);
    CHECK(table.get(NodeStateSlot::LastNode, 5) == -1);
}

TEST_CASE("ref on an unaddressable node does not alias between different slots", "[state]")
{
    NodeStateTable table;
    int& count       = table.ref(NodeStateSlot::CrossTree, 5);
    int& switchCount = table.ref(NodeStateSlot::CrossTreeSwitch, 5);

    count       = 42;
    switchCount = 99;

    CHECK(count == 42);
    CHECK(switchCount == 99);

    CHECK(table.get(NodeStateSlot::CrossTree, 5) == 0);
    CHECK(table.get(NodeStateSlot::CrossTreeSwitch, 5) == 0);
}

TEST_CASE("binding a state table to a reset slab restores its defaults", "[state]")
{
    NodeRowSlab    rows(ownRowCapacity);
    NodeStateTable table;

    table.set(NodeStateSlot::Count, 10, 50);
    CHECK(table.get(NodeStateSlot::Count, 10) == 0);

    table.bind(rows, 0);
    table.set(NodeStateSlot::Count, 10, 50);
    CHECK(table.get(NodeStateSlot::Count, 10) == 50);

    rows.resetAll();
    table.bind(rows, 0);
    CHECK(table.get(NodeStateSlot::Count, 10) == 0);
}

TEST_CASE("incrementing a count already at the largest int leaves it there", "[state]")
{
    constexpr int largestInt = std::numeric_limits<int>::max();

    NodeRowSlab    rows(ownRowCapacity);
    NodeStateTable table;
    table.bind(rows, 0);

    table.set(NodeStateSlot::Count, 10, largestInt);

    CHECK(table.increment(NodeStateSlot::Count, 10) == largestInt);
    CHECK(table.get(NodeStateSlot::Count, 10) == largestInt);
}

TEST_CASE("a traversal on shared rows keeps a count for every node past 1,024", "[state]")
{
    const int nodeTotal = 3000;

    NodeRowSlab    rows(NodeRowSlab::previewRowCapacity);
    NodeStateTable table;

    int countedNodes = 0;

    table.bind(rows, 0);

    for (int nodeId = 0; nodeId < nodeTotal; ++nodeId) {
        table.increment(NodeStateSlot::Count, nodeId);
    }

    for (int nodeId = 0; nodeId < nodeTotal; ++nodeId) {
        if (table.get(NodeStateSlot::Count, nodeId) == 1) {
            countedNodes = countedNodes + 1;
        }
    }

    CHECK(countedNodes == nodeTotal);
    CHECK(rows.rowsInUse == nodeTotal);
}

TEST_CASE("traversals sharing rows keep their own values for one node, and clearing one leaves the other", "[state]")
{
    const int nodeId = 7;

    NodeRowSlab    rows(ownRowCapacity);
    NodeStateTable first;
    NodeStateTable second;

    first .bind(rows, 0);
    second.bind(rows, 1);

    first .set(NodeStateSlot::Count, nodeId, 3);
    second.set(NodeStateSlot::Count, nodeId, 5);

    CHECK(first.get(NodeStateSlot::Count, nodeId) == 3);
    CHECK(second.get(NodeStateSlot::Count, nodeId) == 5);

    first.clear();

    CHECK(first.get(NodeStateSlot::Count, nodeId) == 0);
    CHECK(second.get(NodeStateSlot::Count, nodeId) == 5);
    CHECK(rows.rowsInUse == 1);
}

TEST_CASE("giving back one traversal's rows from a full slab keeps every row of another findable", "[state]")
{
    const int rowCapacity  = 64;
    const int nodesEach    = rowCapacity / 2;
    const int keptOffset   = 100;
    const int keptOwner    = 1;
    const int spreadStride = 7;

    NodeRowSlab    rows(rowCapacity);
    NodeStateTable released;
    NodeStateTable kept;

    int mismatches = 0;

    released.bind(rows, 0);
    kept    .bind(rows, keptOwner);

    for (int node = 0; node < nodesEach; ++node) {
        const int nodeId        = node * spreadStride;
        const int releasedValue = node + 1;
        const int keptValue     = node + keptOffset;

        released.set(NodeStateSlot::Count, nodeId, releasedValue);
        kept    .set(NodeStateSlot::Count, nodeId, keptValue);
    }

    released.clear();

    for (int node = 0; node < nodesEach; ++node) {
        const int nodeId    = node * spreadStride;
        const int keptValue = node + keptOffset;

        if (kept.get(NodeStateSlot::Count, nodeId) != keptValue || released.get(NodeStateSlot::Count, nodeId) != 0) {
            mismatches = mismatches + 1;
        }
    }

    CHECK(mismatches == 0);
    CHECK(rows.rowsInUse == nodesEach);
}

TEST_CASE("once every shared row is taken further writes are dropped, a count without a row reads as having reached its limit, and the rows already held keep their values", "[state]")
{
    const int rowCapacity  = 4;
    const int starvedNode  = 9;
    const int heldValue    = 2;
    const int droppedValue = 5;
    const int sinkValue    = 6;

    const int lastFilledNode = rowCapacity - 1;

    NodeRowSlab    rows(rowCapacity);
    NodeStateTable filling;
    NodeStateTable starved;

    filling.bind(rows, 0);
    starved.bind(rows, 1);

    for (int nodeId = 0; nodeId < rowCapacity; ++nodeId) {
        filling.set(NodeStateSlot::Count, nodeId, heldValue);
    }

    starved.set(NodeStateSlot::Count, starvedNode, droppedValue);
    starved.ref(NodeStateSlot::CrossTree, starvedNode) = sinkValue;

    CHECK(starved.get(NodeStateSlot::Count, starvedNode) == NodeStateTable::limitReachedCount);
    CHECK(starved.ref(NodeStateSlot::CrossTree, starvedNode) == NodeStateTable::limitReachedCount);
    CHECK(filling.get(NodeStateSlot::Count, lastFilledNode) == heldValue);

    filling.clear();

    starved.set(NodeStateSlot::Count, starvedNode, droppedValue);

    CHECK(starved.get(NodeStateSlot::Count, starvedNode) == droppedValue);
}

TEST_CASE("a pool gives a traversal's rows back when it is erased or cleared, and an ended one keeps them", "[state]")
{
    const int poolCapacity = 4;
    const int nodeId       = 5;
    const int rootId       = 1;
    const int erasedRunId  = 1;
    const int endedRunId   = 2;
    const int reusedRunId  = 3;
    const int clearedRunId = 4;
    const int erasedCount  = 3;
    const int endedCount   = 4;

    TraversalPool pool(poolCapacity, ownRowCapacity, NativeTraversalRule::instance());

    TraversalPool::Instance* const erased = pool.acquire(erasedRunId, rootId, TraversalInfo::Settings {});
    TraversalPool::Instance* const ended  = pool.acquire(endedRunId, rootId, TraversalInfo::Settings {});

    REQUIRE(erased != nullptr);
    REQUIRE(ended != nullptr);
    REQUIRE(ended->logic.state == TraversalLogic::TraversalState::End);

    erased->logic.childSelector.nodeState.set(NodeStateSlot::Count, nodeId, erasedCount);
    ended ->logic.childSelector.nodeState.set(NodeStateSlot::Count, nodeId, endedCount);

    pool.erase(erasedRunId);

    CHECK(pool.nodeStateRows.rowsInUse == 1);
    CHECK(ended->logic.childSelector.nodeState.get(NodeStateSlot::Count, nodeId) == endedCount);

    TraversalPool::Instance* const reused = pool.acquire(reusedRunId, rootId, TraversalInfo::Settings {});

    REQUIRE(reused != nullptr);
    CHECK(reused->logic.childSelector.nodeState.get(NodeStateSlot::Count, nodeId) == 0);

    reused->logic.childSelector.nodeState.set(NodeStateSlot::Count, nodeId, erasedCount);

    pool.clear();

    CHECK(pool.nodeStateRows.rowsInUse == 0);

    TraversalPool::Instance* const afterClear = pool.acquire(clearedRunId, rootId, TraversalInfo::Settings {});

    REQUIRE(afterClear != nullptr);

    afterClear->logic.childSelector.nodeState.increment(NodeStateSlot::Count, nodeId);

    CHECK(afterClear->logic.childSelector.nodeState.get(NodeStateSlot::Count, nodeId) == 1);
    CHECK(pool.nodeStateRows.rowsInUse == 1);
}

static GraphSnapshot::NodeMap weightedShapeWith(int firstProbability, int secondProbability)
{
    GraphSnapshot::Node weightedRoot = makeNode(1, 0, NodeInfo::Kind::Root, 1, { 2, 3 });

    GraphSnapshot::Node first  = makeNode(2, 1, NodeInfo::Kind::Node, 1, {});
    GraphSnapshot::Node second = makeNode(3, 1, NodeInfo::Kind::Node, 1, {});

    first.probability  = firstProbability;
    second.probability = secondProbability;

    return makeMap({ weightedRoot, first, second });
}

TEST_CASE("a negative probability walks like a probability of 0, as a node traversal and as a modulator walk", "[traversal][parity][probability]")
{
    const int steps = 24;

    const GraphSnapshot::NodeMap negative = weightedShapeWith(-30, 50);
    const GraphSnapshot::NodeMap zero     = weightedShapeWith(0, 50);

    CHECK(walkPrimary(negative, 1, steps, NativeTraversalRule::instance()) == walkPrimary(zero, 1, steps, NativeTraversalRule::instance()));
    CHECK(walkModulator(mirrorAsModulators(negative), 1, steps) == walkModulator(mirrorAsModulators(zero), 1, steps));
}

TEST_CASE("a negative probability weighs the same as a probability of 0", "[traversal][probability]")
{
    constexpr int sharedCountLimit    = 1;
    constexpr int drawnValue          = 30;
    constexpr int negativeProbability = -30;
    constexpr int plainProbability    = 50;

    WeightedPick withNegative;
    WeightedPick withZero;

    withNegative.tally(sharedCountLimit, negativeProbability);
    withNegative.tally(sharedCountLimit, plainProbability);
    withZero.tally(sharedCountLimit, 0);
    withZero.tally(sharedCountLimit, plainProbability);

    REQUIRE(withNegative.draw(drawnValue));
    REQUIRE(withZero.draw(drawnValue));

    CHECK(withNegative.accepts(sharedCountLimit, negativeProbability) == withZero.accepts(sharedCountLimit, 0));
    CHECK(withNegative.accepts(sharedCountLimit, plainProbability) == withZero.accepts(sharedCountLimit, plainProbability));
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

    GraphSnapshot::Node host = makeNode(2, 1, NodeInfo::Kind::Node, 1, { 10, 3 });
    host.alternativeRootId = 10;

    GraphSnapshot::Node alternative = makeNode(10, 2, NodeInfo::Kind::Alternative, 1, {});
    alternative.alternativeRootId = 10;

    const GraphSnapshot::NodeMap nodes = makeMap({
        makeNode(1, 0, NodeInfo::Kind::Root, 1, { 2 }),
        host,
        makeNode(3, 2, NodeInfo::Kind::Node,     1, {}),
        alternative
    });

    ScriptRunStack runs;

    NodeRowSlab    rows(ownRowCapacity);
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

TEST_CASE("a preview at count N takes the child the live walk takes on its Nth visit", "[traversal][preview]")
{
    const GraphSnapshot::NodeMap          nodes = countLimitShape();
    const std::vector<int> live  = walkPrimary(nodes, 1, 7, NativeTraversalRule::instance());

    for (int visit = 1; visit <= 4; ++visit) {
        const std::vector<int> expected { 1, live[static_cast<std::size_t>(visit * 2 - 1)] };

        CHECK(walkPreview(nodes, 1, -1, visit) == expected);
    }
}

TEST_CASE("a preview at count N voices the alternative the live walk voices on its Nth visit", "[traversal][preview]")
{
    const GraphSnapshot::NodeMap nodes = alternativeShape(1);

    NodeRowSlab    rows(ownRowCapacity);
    TraversalLogic live;

    live.childSelector.nodeState.bind(rows, 0);
    live.reset(1, TraversalInfo::Settings {});
    live.begin(nodes, 1, 0);

    std::vector<int> liveHostVisits;

    for (int step = 0; step < maxPreviewSteps && liveHostVisits.size() < 5; ++step) {
        const TraversalLogic::StepResult result = live.handleNodeEvent(nodes);

        if (result.enteredId == 2) {
            liveHostVisits.push_back(result.enteredAlternativeId);
        }
    }

    REQUIRE(liveHostVisits.size() == 5);

    for (int visit = 1; visit <= 5; ++visit) {
        const int        liveAlternative = liveHostVisits[static_cast<std::size_t>(visit - 1)];
        std::vector<int> expected { 2 };

        if (liveAlternative != -1) {
            expected.push_back(liveAlternative);
        }

        CHECK(walkPreview(nodes, 2, -1, visit) == expected);
    }
}

TEST_CASE("a preview started on an alternative voices it on its host", "[traversal][preview]")
{
    const std::vector<int> expected { 2, 11 };

    CHECK(walkPreview(alternativeShape(1), 2, 11, 1) == expected);
}

TEST_CASE("a preview ends at its leaf and pushes no counts", "[traversal][preview]")
{
    const GraphSnapshot::NodeMap          nodes = chainShape();
    const std::vector<int> expected { 1, 2, 3 };

    NodeRowSlab    rows(ownRowCapacity);
    TraversalLogic logic;

    logic.childSelector.nodeState.bind(rows, 0);
    logic.reset(1, TraversalInfo::Settings {});
    logic.mode = TraversalMode::Preview;
    logic.beginPreview(nodes, 1, -1);

    CHECK_FALSE(logic.handleNodeEvent(nodes).pushCounts);
    CHECK(walkPreview(nodes, 1, -1, 1) == expected);
}

TEST_CASE("a preview plays each sub loop once and walks on", "[traversal][preview]")
{
    SECTION("sub loop") {
        const std::vector<int> expected { 1, 2, 3 };

        CHECK(walkPreview(subLoopShape(), 1, -1, 1) == expected);
    }

    SECTION("encapsulated group") {
        const std::vector<int> expected { 1, 2, 3, 4 };

        CHECK(walkPreview(encapsulationShape(), 1, -1, 1) == expected);
    }
}

TEST_CASE("a repeating preview returns to the node it started on, not to the root", "[traversal][preview]")
{
    SECTION("within one tree") {
        const GraphSnapshot::NodeMap          nodes = chainShape();
        const std::vector<int> expected { 2, 3, 2, 3, 2, 3, 2 };

        NodeRowSlab      rows(ownRowCapacity);
        TraversalLogic   logic;
        std::vector<int> visited;

        logic.childSelector.nodeState.bind(rows, 0);
        logic.reset(1, TraversalInfo::Settings {});
        logic.mode = TraversalMode::Preview;
        logic.beginPreview(nodes, 2, -1);
        logic.loop.limit = 0;

        visited.push_back(logic.primary.target);

        for (int step = 0; step < 6; ++step) {
            visited.push_back(logic.handleNodeEvent(nodes).enteredId);
        }

        CHECK(visited == expected);
    }

    SECTION("after a traversal arrow into another tree") {
        GraphSnapshot::Node leaving = makeNode(2, 1, NodeInfo::Kind::Node, 1, { 5 });
        leaving.connections[0].isTreeJump = true;

        GraphSnapshot::Node root = makeNode(1, 0, NodeInfo::Kind::Root, 1, { 2 });
        GraphSnapshot::Node foreignRoot = makeNode(5, 0, NodeInfo::Kind::Root, 1, { 6 });
        GraphSnapshot::Node foreignLeaf = makeNode(6, 5, NodeInfo::Kind::Node, 1, {});

        root.graphID        = 1;
        leaving.graphID     = 1;
        foreignRoot.graphID = 5;
        foreignLeaf.graphID = 5;

        const GraphSnapshot::NodeMap          nodes = makeMap({ root, leaving, foreignRoot, foreignLeaf });
        const std::vector<int> expected { 2, 5, 6, 2, 5, 6, 2 };

        NodeRowSlab      rows(ownRowCapacity);
        TraversalLogic   logic;
        std::vector<int> visited;

        logic.childSelector.nodeState.bind(rows, 0);
        logic.reset(1, TraversalInfo::Settings {});
        logic.mode = TraversalMode::Preview;
        logic.beginPreview(nodes, 2, -1);
        logic.loop.limit = 0;

        visited.push_back(logic.primary.target);

        for (int step = 0; step < 6; ++step) {
            visited.push_back(logic.handleNodeEvent(nodes).enteredId);
        }

        CHECK(visited == expected);
        CHECK(logic.rootId == 1);
    }

    SECTION("a loop limit of 1 set mid walk ends it at the end of the pass") {
        const GraphSnapshot::NodeMap          nodes = chainShape();
        const std::vector<int> expected { 2, 3, 2, 3 };

        NodeRowSlab      rows(ownRowCapacity);
        TraversalLogic   logic;
        std::vector<int> visited;

        logic.childSelector.nodeState.bind(rows, 0);
        logic.reset(1, TraversalInfo::Settings {});
        logic.mode = TraversalMode::Preview;
        logic.beginPreview(nodes, 2, -1);
        logic.loop.limit = 0;

        visited.push_back(logic.primary.target);

        for (int step = 0; step < 3; ++step) {
            visited.push_back(logic.handleNodeEvent(nodes).enteredId);
        }

        logic.loop.limit = 1;

        CHECK(logic.handleNodeEvent(nodes).kind == TraversalLogic::StepResult::Kind::Ended);
        CHECK(visited == expected);
    }
}

TEST_CASE("once every row is taken, a count the table holds no row for reads as having reached its limit, and a node it names still reads as none", "[traversal]")
{
    constexpr int onlyRow     = 1;
    constexpr int rowOwner    = 0;
    constexpr int keptNodeId  = 1;
    constexpr int rowlessId   = 2;
    constexpr int untouchedId = 3;
    constexpr int noNode      = -1;

    NodeRowSlab    rows(onlyRow);
    NodeStateTable table;

    table.bind(rows, rowOwner);

    const int keptCount    = table.increment(NodeStateSlot::SubRootCount, keptNodeId);
    const int rowlessCount = table.increment(NodeStateSlot::SubRootCount, rowlessId);

    CHECK(keptCount == 1);
    CHECK(rowlessCount == NodeStateTable::limitReachedCount);
    CHECK(table.get(NodeStateSlot::Trigger, untouchedId) == NodeStateTable::limitReachedCount);
    CHECK(table.get(NodeStateSlot::LastNode, untouchedId) == noNode);
    CHECK(table.get(NodeStateSlot::SubRootCount, keptNodeId) == keptCount);

    table.clear();

    CHECK(table.get(NodeStateSlot::Trigger, untouchedId) == 0);
}
