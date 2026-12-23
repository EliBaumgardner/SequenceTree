import "Support/Catch2.h";
import SequenceTree.Core;
import SequenceTree.CoreTestSupport;
import std;

TEST_CASE("a modulator root starts on its count limit, and an unsynced one is not restarted mid walk", "[traversal]")
{
    GraphSnapshot::Node host = makeNode(1, std::nullopt, NodeInfo::Kind::Root, 1, { 20 });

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

    NodeRowSlab rows(ownRowCapacity);

    TraversalLogic logic;

    logic.childSelector.nodeState.bind(rows, 0);

    logic.reset(NodeInfo::Id { 1 }, TraversalInfo::Settings {});

    CHECK(logic.mod.findActiveModulatorRoot(synced, logic.childSelector, NodeInfo::Id { 1 }) == std::nullopt);

    logic.childSelector.nodeState.set(NodeStateSlot::Count, NodeInfo::Id { 1 }, 1);

    CHECK(logic.mod.findActiveModulatorRoot(synced, logic.childSelector, NodeInfo::Id { 1 }) == NodeInfo::Id { 20 });
    CHECK(logic.mod.findActiveModulatorRoot(unsynced, logic.childSelector, NodeInfo::Id { 1 }) == NodeInfo::Id { 20 });
    CHECK(logic.mod.findActiveModulatorRoot(disabled, logic.childSelector, NodeInfo::Id { 1 }) == std::nullopt);

    logic.mod.activate(NodeInfo::Id { 20 }, NodeInfo::Id { 1 });

    CHECK(logic.mod.findActiveModulatorRoot(synced, logic.childSelector, NodeInfo::Id { 1 }) == NodeInfo::Id { 20 });
    CHECK(logic.mod.findActiveModulatorRoot(unsynced, logic.childSelector, NodeInfo::Id { 1 }) == std::nullopt);
}

TEST_CASE("the modulator walk starts on its host, steps under it and stops outside it", "[traversal]")
{
    const GraphSnapshot::Node host       = makeNode(1, std::nullopt, NodeInfo::Kind::Root, 1, { 2, 20 });
    const GraphSnapshot::Node descendant = makeNode(2, 1, NodeInfo::Kind::Node, 1, {});
    const GraphSnapshot::Node outside    = makeNode(3, std::nullopt, NodeInfo::Kind::Node, 1, {});

    const GraphSnapshot::NodeMap nodes = makeMap({
        host,
        descendant,
        outside,
        makeNode(20, 1, NodeInfo::Kind::ModulatorRoot, 1, { 21 }),
        makeNode(21, 20, NodeInfo::Kind::Modulator, 1, {})
    });

    NodeRowSlab rows(ownRowCapacity);

    TraversalLogic logic;

    logic.childSelector.nodeState.bind(rows, 0);

    logic.reset(NodeInfo::Id { 1 }, TraversalInfo::Settings {});

    CHECK(logic.mod.followMainWalk(nodes, logic.childSelector, host, false) == ModulatorWalk::Change::Started);
    CHECK(logic.mod.walker.target == NodeInfo::Id { 20 });
    CHECK(logic.mod.gate.hostId == NodeInfo::Id { 1 });

    static_cast<void>(logic.decideNextModulator(nodes));

    CHECK(logic.mod.followMainWalk(nodes, logic.childSelector, descendant, false) == ModulatorWalk::Change::Advanced);
    CHECK(logic.mod.walker.target == NodeInfo::Id { 21 });
    CHECK(logic.mod.followMainWalk(nodes, logic.childSelector, outside, false) == ModulatorWalk::Change::Stopped);
    CHECK(! logic.mod.isActive());
}

TEST_CASE("a modulator walk unfolds the same sequence as a node traversal", "[traversal][parity]")
{
    const int steps = 24;

    SECTION("chain") {
        CHECK(walkModulator(mirrorAsModulators(chainShape()), 1, steps)
              == walkPrimary(chainShape(), 1, steps));
    }

    SECTION("count limits") {
        CHECK(walkModulator(mirrorAsModulators(countLimitShape()), 1, steps)
              == walkPrimary(countLimitShape(), 1, steps));
    }

    SECTION("switch count") {
        CHECK(walkModulator(mirrorAsModulators(switchCountShape()), 1, steps)
              == walkPrimary(switchCountShape(), 1, steps));
    }

    SECTION("sub loop") {
        CHECK(walkModulator(mirrorAsModulators(subLoopShape()), 1, steps)
              == walkPrimary(subLoopShape(), 1, steps));
    }

    SECTION("sub loop with an alternative") {
        CHECK(walkModulator(mirrorAsModulators(subLoopWithAlternativeShape()), 1, steps)
              == walkPrimary(subLoopWithAlternativeShape(), 1, steps));
    }

    SECTION("trigger limit") {
        CHECK(walkModulator(mirrorAsModulators(triggerLimitShape()), 1, steps)
              == walkPrimary(triggerLimitShape(), 1, steps));
    }

    SECTION("alternatives") {
        CHECK(walkModulator(mirrorAsModulators(alternativeShape(1)), 1, steps)
              == walkPrimary(alternativeShape(1), 1, steps));
    }

    SECTION("held alternatives") {
        CHECK(walkModulator(mirrorAsModulators(alternativeShape(3)), 1, steps)
              == walkPrimary(alternativeShape(3), 1, steps));
    }

    SECTION("host hold beside an alternative") {
        CHECK(walkModulator(mirrorAsModulators(hostHoldWithAlternativeShape()), 1, steps)
              == walkPrimary(hostHoldWithAlternativeShape(), 1, steps));
    }

    SECTION("encapsulation") {
        CHECK(walkModulator(mirrorAsModulators(encapsulationShape()), 1, steps)
              == walkPrimary(encapsulationShape(), 1, steps));
    }

    SECTION("encapsulation entered from the root") {
        GraphSnapshot::Node entryRoot = makeNode(1, std::nullopt, NodeInfo::Kind::Root, 1, { 2 });
        entryRoot.encapsulationEntryId = NodeInfo::Id { 1 };
        entryRoot.subLoopCountLimit    = 2;

        GraphSnapshot::Node member = makeNode(2, 1, NodeInfo::Kind::Node, 1, { 3 });
        member.encapsulationEntryId = NodeInfo::Id { 1 };

        const GraphSnapshot::NodeMap nodes = makeMap({ entryRoot, member, makeNode(3, 2, NodeInfo::Kind::Node, 1, {}) });

        CHECK(walkModulator(mirrorAsModulators(nodes), 1, steps)
              == walkPrimary(nodes, 1, steps));
    }

    SECTION("stepping into a tree") {
        for (int foreignLoopLimit : { 0, 1, 2 }) {
            CHECK(walkModulator(mirrorAsModulators(stepIntoTreeShape(foreignLoopLimit)), 1, steps)
                  == walkPrimary(stepIntoTreeShape(foreignLoopLimit), 1, steps));
        }
    }
}

TEST_CASE("node ids past the state table size walk like small ones", "[traversal][parity]")
{
    const int steps  = 24;
    const int offset = 5000;

    GraphSnapshot::NodeMap shifted;

    for (const auto& node : switchCountShape().sortedById) {
        GraphSnapshot::Node moved = *node;

        moved.nodeID = NodeInfo::Id { std::to_underlying(moved.nodeID) + offset };

        if (moved.parentId.has_value()) {
            moved.parentId = NodeInfo::Id { std::to_underlying(*moved.parentId) + offset };
        }

        for (GraphSnapshot::Connection& connection : moved.connections) {
            connection.childId = NodeInfo::Id { std::to_underlying(connection.childId) + offset };
        }

        shifted.sortedById.push_back(std::make_shared<const GraphSnapshot::Node>(moved));
    }

    VisitedIds expected = walkPrimary(switchCountShape(), 1, steps);

    for (std::optional<int>& id : expected) {
        id = *id + offset;
    }

    CHECK(walkPrimary(shifted, 1 + offset, steps) == expected);
    CHECK(walkModulator(mirrorAsModulators(shifted), 1 + offset, steps) == expected);
}
