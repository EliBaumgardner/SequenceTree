import "Support/Catch2.h";
import SequenceTree.Core;
import SequenceTree.CoreTestSupport;
import std;

TEST_CASE("a stepped into tree loops as many times as its loop limit, then returns home", "[traversal]")
{
    SECTION("loop limit 1 passes through once") {
        const VisitedIds expected { 1, 2, 5, 6, 1, 2, 5, 6, 1 };

        CHECK(walkPrimary(stepIntoTreeShape(1), 1, 8) == expected);
    }

    SECTION("loop limit 2 loops twice") {
        const VisitedIds expected { 1, 2, 5, 6, 5, 6, 1, 2, 5, 6, 5, 6, 1 };

        CHECK(walkPrimary(stepIntoTreeShape(2), 1, 12) == expected);
    }

    SECTION("loop limit 0 never returns home") {
        const VisitedIds expected { 1, 2, 5, 6, 5, 6, 5, 6, 5, 6, 5 };

        CHECK(walkPrimary(stepIntoTreeShape(0), 1, 10) == expected);
    }
}

TEST_CASE("a tree stepped into from inside a sub loop finishes its loops before the sub loop repeats", "[traversal]")
{
    GraphSnapshot::Node loopEntry   = makeNode(2, 1, NodeInfo::Kind::Node, 1, { 5 });
    GraphSnapshot::Node foreignRoot = makeNode(5, 2, NodeInfo::Kind::Root, 1, { 6 });

    loopEntry.subLoopCountLimit   = 2;
    foreignRoot.subLoopCountLimit = 2;

    const GraphSnapshot::NodeMap nodes = makeMap({
        makeNode(1, std::nullopt, NodeInfo::Kind::Root, 1, { 2 }),
        loopEntry,
        foreignRoot,
        makeNode(6, 5, NodeInfo::Kind::Node, 1, {})
    });

    const VisitedIds expected { 1, 2, 5, 6, 5, 6, 2, 5, 6, 5, 6, 1 };

    CHECK(walkPrimary(nodes, 1, 11) == expected);
}

TEST_CASE("a traversal arrow relocates the walker onto the other tree for good", "[traversal]")
{
    GraphSnapshot::Node leaving = makeNode(2, 1, NodeInfo::Kind::Node, 1, { 5 });

    leaving.connections[0].isTreeJump = true;

    const GraphSnapshot::NodeMap nodes = makeMap({
        makeNode(1, std::nullopt, NodeInfo::Kind::Root, 1, { 2 }),
        leaving,
        makeNode(5, std::nullopt, NodeInfo::Kind::Root, 2, { 6 }),
        makeNode(6, 5, NodeInfo::Kind::Node,     1, {})
    });

    const VisitedIds expected { 1, 2, 1, 2, 5, 6, 5, 6, 5 };

    CHECK(walkPrimary(nodes, 1, 8) == expected);

    NodeRowSlab rows(ownRowCapacity);

    TraversalLogic logic;

    TraversalLogic::StepResult jump;

    logic.childSelector.nodeState.bind(rows, 0);

    logic.reset(NodeInfo::Id { 1 }, TraversalInfo::Settings {});
    logic.begin(nodes, NodeInfo::Id { 1 }, 0);

    for (int step = 0; step < 4; ++step) {
        jump = logic.handleNodeEvent(nodes);
    }

    CHECK(jump.kind == TraversalLogic::StepResult::Kind::JumpedToTree);
    CHECK(jump.jumpedFromRootId == NodeInfo::Id { 1 });
    CHECK(jump.enteredId == NodeInfo::Id { 5 });
    CHECK(logic.rootId == NodeInfo::Id { 5 });
}

TEST_CASE("a walk that moves to another tree repeats it as often as that tree's loop limit says", "[traversal]")
{
    constexpr int foreignLoopLimit = 2;
    constexpr int stepsToTheEnd    = 6;

    GraphSnapshot::Node leaving     = makeNode(2, 1, NodeInfo::Kind::Node, 1, { 5 });
    GraphSnapshot::Node foreignRoot = makeNode(5, std::nullopt, NodeInfo::Kind::Root, 1, { 6 });

    leaving.connections[0].isTreeJump = true;
    foreignRoot.graphLoopLimit        = foreignLoopLimit;

    const GraphSnapshot::NodeMap nodes = makeMap({
        makeNode(1, std::nullopt, NodeInfo::Kind::Root, 1, { 2 }),
        leaving,
        foreignRoot,
        makeNode(6, 5, NodeInfo::Kind::Node, 1, {})
    });

    NodeRowSlab rows(ownRowCapacity);

    TraversalLogic logic;

    VisitedIds entered;

    logic.childSelector.nodeState.bind(rows, 0);

    logic.reset(NodeInfo::Id { 1 }, TraversalInfo::Settings {});
    logic.begin(nodes, NodeInfo::Id { 1 }, 0);

    for (int step = 0; step < stepsToTheEnd; ++step) {
        entered.push_back(visitedId(logic.handleNodeEvent(nodes).enteredId));
    }

    const VisitedIds expected { 2, 5, 6, 5, 6, std::nullopt };

    CHECK(entered == expected);
    CHECK_FALSE(logic.shouldTraverse());
}

TEST_CASE("a traversal arrow on the voiced alternative relocates the walker", "[traversal]")
{
    const VisitedIds expected { 1, 2, 1, 2, 10, 5, 6, 5, 6, 5, 6, 5 };

    CHECK(walkPrimary(alternativeShapeWithTreeJump(10, 1), 1, 10) == expected);
}

TEST_CASE("a host's traversal arrow waits while one of its alternatives is voiced", "[traversal]")
{
    const VisitedIds expected { 1, 2, 1, 2, 10, 1, 2, 11, 1, 2, 5, 6, 5 };

    CHECK(walkPrimary(alternativeShapeWithTreeJump(2, 2), 1, 10) == expected);
}

TEST_CASE("a cross root tree connection fires on its count limit and holds for its switch count", "[traversal]")
{
    GraphSnapshot::Node host        = makeNode(1, std::nullopt, NodeInfo::Kind::Root, 1, { 5, 7 });
    GraphSnapshot::Node foreignRoot = makeNode(5, std::nullopt, NodeInfo::Kind::Root, 2, {});

    host.connections[0].isCrossRoot = true;
    host.connections[1].isCrossRoot = true;
    foreignRoot.switchCountLimit    = 3;

    host.connections[1].disabledTraversals.push_back(TraversalInfo::Key {});

    const GraphSnapshot::NodeMap nodes = makeMap({
        host,
        foreignRoot,
        makeNode(7, std::nullopt, NodeInfo::Kind::Root, 1, {})
    });

    const std::vector<int> expected     { 0, 1, 1, 1, 0, 1, 1, 1 };
    const VisitedIds       neverEntered { 1, 1, 1, 1 };

    NodeRowSlab rows(ownRowCapacity);

    TraversalLogic logic;

    BoundedList<NodeInfo::Id> spawned(TraversalLogic::maxCrossTreeTargets);

    std::vector<int> spawnedPerVisit;

    logic.childSelector.nodeState.bind(rows, 0);

    logic.reset(NodeInfo::Id { 1 }, TraversalInfo::Settings {});
    logic.begin(nodes, NodeInfo::Id { 1 }, 0);

    for (int visit = 0; visit < 8; ++visit) {
        logic.advanceCrossTreeCounts(nodes, spawned);

        const int spawnedThisVisit = static_cast<int>(spawned.size());

        spawnedPerVisit.push_back(spawnedThisVisit);

        if (!spawned.empty()) {
            CHECK(spawned.front() == NodeInfo::Id { 5 });
        }
    }

    CHECK(spawnedPerVisit == expected);
    CHECK(walkPrimary(nodes, 1, 3) == neverEntered);
}
