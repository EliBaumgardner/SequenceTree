#include <catch2/catch_test_macros.hpp>

#include "Core/Traversal/TraversalLogic.h"
#include "Support/TraversalShapes.h"
#include "Support/TraversalWalks.h"

#include <vector>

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

    NodeRowSlab rows(ownRowCapacity);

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

    NodeRowSlab rows(ownRowCapacity);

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
