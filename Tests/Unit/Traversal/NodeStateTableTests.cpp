import "JuceKit/Catch2.h";
import SequenceTree.Core;
import SequenceTree.CoreTestSupport;
import std;

TEST_CASE("every row of the state table holds its own value when the ids are far apart and every row is taken", "[state]")
{
    NodeRowSlab rows(ownRowCapacity);

    NodeStateTable table;

    int mismatches = 0;

    table.bind(rows, 0);

    const int spreadStride = ownRowCapacity * NodeRowSlab::bucketsPerRow;

    for (int row = 0; row < ownRowCapacity; ++row) {
        const NodeInfo::Id nodeId { row * spreadStride };
        const NodeInfo::Id lastId { row };

        const int count = row + 1;

        table.set(NodeStateSlot::Count, nodeId, count);
        table.setChoice(NodeChoiceSlot::LastNode, nodeId, lastId);
    }

    for (int row = 0; row < ownRowCapacity; ++row) {
        const NodeInfo::Id nodeId { row * spreadStride };
        const NodeInfo::Id lastId { row };

        if (table.get(NodeStateSlot::Count, nodeId) != row + 1
            || table.getChoice(NodeChoiceSlot::LastNode, nodeId) != lastId
            || table.get(NodeStateSlot::Trigger, nodeId) != 0) {
            mismatches = mismatches + 1;
        }
    }

    CHECK(mismatches == 0);
    CHECK(table.get(NodeStateSlot::Count, NodeInfo::Id { 1 }) == 0);
}

TEST_CASE("clearing the state table restores every default and frees every row", "[state]")
{
    NodeRowSlab rows(ownRowCapacity);

    NodeStateTable table;

    const int freshIdOffset = 100000;

    const NodeInfo::Id firstNode {};
    const NodeInfo::Id firstFreshNode { freshIdOffset };
    const NodeInfo::Id lastFreshNode { freshIdOffset + ownRowCapacity - 1 };

    table.bind(rows, 0);

    for (int node = 0; node < ownRowCapacity; ++node) {
        const NodeInfo::Id nodeId { node };

        table.set(NodeStateSlot::Count, nodeId, 5);
        table.setVoice(nodeId, NodeInfo::Id { 9 });
    }

    table.clear();

    CHECK(table.get(NodeStateSlot::Count, firstNode) == 0);
    CHECK(std::holds_alternative<NoVoiceChosen>(table.getVoice(firstNode)));
    CHECK(table.getChoice(NodeChoiceSlot::SwitchCandidate, firstNode) == std::nullopt);

    for (int node = 0; node < ownRowCapacity; ++node) {
        const NodeInfo::Id freshNodeId { node + freshIdOffset };

        table.increment(NodeStateSlot::Count, freshNodeId);
    }

    CHECK(table.get(NodeStateSlot::Count, firstFreshNode) == 1);
    CHECK(table.get(NodeStateSlot::Count, lastFreshNode) == 1);
    CHECK(table.get(NodeStateSlot::Count, firstNode) == 0);
}

TEST_CASE("an unprepared state table drops every write and reads defaults", "[state]")
{
    NodeStateTable table;

    table.set(NodeStateSlot::Count, NodeInfo::Id { 5 }, 3);
    table.ref(NodeStateSlot::CrossTree, NodeInfo::Id { 5 }) = 7;

    CHECK(table.increment(NodeStateSlot::Count, NodeInfo::Id { 5 }) == 0);
    CHECK(table.get(NodeStateSlot::Count, NodeInfo::Id { 5 }) == 0);
    CHECK(table.get(NodeStateSlot::CrossTree, NodeInfo::Id { 5 }) == 0);
    CHECK(table.getChoice(NodeChoiceSlot::LastNode, NodeInfo::Id { 5 }) == std::nullopt);
}

TEST_CASE("ref on an unaddressable node does not alias between different slots", "[state]")
{
    NodeStateTable table;

    int& count       = table.ref(NodeStateSlot::CrossTree, NodeInfo::Id { 5 });
    int& switchCount = table.ref(NodeStateSlot::CrossTreeSwitch, NodeInfo::Id { 5 });

    count       = 42;
    switchCount = 99;

    CHECK(count == 42);
    CHECK(switchCount == 99);
    CHECK(table.get(NodeStateSlot::CrossTree, NodeInfo::Id { 5 }) == 0);
    CHECK(table.get(NodeStateSlot::CrossTreeSwitch, NodeInfo::Id { 5 }) == 0);
}

TEST_CASE("binding a state table to a reset slab restores its defaults", "[state]")
{
    NodeRowSlab rows(ownRowCapacity);

    NodeStateTable table;

    table.set(NodeStateSlot::Count, NodeInfo::Id { 10 }, 50);

    CHECK(table.get(NodeStateSlot::Count, NodeInfo::Id { 10 }) == 0);

    table.bind(rows, 0);
    table.set(NodeStateSlot::Count, NodeInfo::Id { 10 }, 50);

    CHECK(table.get(NodeStateSlot::Count, NodeInfo::Id { 10 }) == 50);

    rows.resetAll();

    table.bind(rows, 0);

    CHECK(table.get(NodeStateSlot::Count, NodeInfo::Id { 10 }) == 0);
}

TEST_CASE("incrementing a count already at the largest int leaves it there", "[state]")
{
    constexpr int largestInt = std::numeric_limits<int>::max();

    NodeRowSlab rows(ownRowCapacity);

    NodeStateTable table;

    table.bind(rows, 0);
    table.set(NodeStateSlot::Count, NodeInfo::Id { 10 }, largestInt);

    CHECK(table.increment(NodeStateSlot::Count, NodeInfo::Id { 10 }) == largestInt);
    CHECK(table.get(NodeStateSlot::Count, NodeInfo::Id { 10 }) == largestInt);
}

TEST_CASE("a traversal on shared rows keeps a count for every node past 1,024", "[state]")
{
    const int nodeTotal = 3000;

    NodeRowSlab rows(NodeRowSlab::previewRowCapacity);

    NodeStateTable table;

    int countedNodes = 0;

    table.bind(rows, 0);

    for (int node = 0; node < nodeTotal; ++node) {
        const NodeInfo::Id nodeId { node };

        table.increment(NodeStateSlot::Count, nodeId);
    }

    for (int node = 0; node < nodeTotal; ++node) {
        const NodeInfo::Id nodeId { node };

        if (table.get(NodeStateSlot::Count, nodeId) == 1) {
            countedNodes = countedNodes + 1;
        }
    }

    CHECK(countedNodes == nodeTotal);
    CHECK(rows.rowsInUse == nodeTotal);
}

TEST_CASE("traversals sharing rows keep their own values for one node, and clearing one leaves the other", "[state]")
{
    const NodeInfo::Id nodeId { 7 };

    NodeRowSlab rows(ownRowCapacity);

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

    NodeRowSlab rows(rowCapacity);

    NodeStateTable released;
    NodeStateTable kept;

    int mismatches = 0;

    released.bind(rows, 0);
    kept    .bind(rows, keptOwner);

    for (int node = 0; node < nodesEach; ++node) {
        const NodeInfo::Id nodeId { node * spreadStride };

        const int releasedValue = node + 1;
        const int keptValue     = node + keptOffset;

        released.set(NodeStateSlot::Count, nodeId, releasedValue);
        kept    .set(NodeStateSlot::Count, nodeId, keptValue);
    }

    released.clear();

    for (int node = 0; node < nodesEach; ++node) {
        const NodeInfo::Id nodeId { node * spreadStride };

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
    const int rowCapacity    = 4;
    const int heldValue      = 2;
    const int droppedValue   = 5;
    const int sinkValue      = 6;

    const NodeInfo::Id starvedNode    { 9 };
    const NodeInfo::Id lastFilledNode { rowCapacity - 1 };

    NodeRowSlab rows(rowCapacity);

    NodeStateTable filling;
    NodeStateTable starved;

    filling.bind(rows, 0);
    starved.bind(rows, 1);

    for (int node = 0; node < rowCapacity; ++node) {
        const NodeInfo::Id nodeId { node };

        filling.set(NodeStateSlot::Count, nodeId, heldValue);
    }

    CHECK_FALSE(rows.ranOut);

    starved.set(NodeStateSlot::Count, starvedNode, droppedValue);
    starved.ref(NodeStateSlot::CrossTree, starvedNode) = sinkValue;

    CHECK(rows.ranOut);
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
    const NodeInfo::Id nodeId { 5 };
    const NodeInfo::Id rootId { 1 };

    const int erasedRunId  = 1;
    const int endedRunId   = 2;
    const int reusedRunId  = 3;
    const int clearedRunId = 4;
    const int erasedCount  = 3;
    const int endedCount   = 4;

    TraversalPool pool(poolCapacity, ownRowCapacity);

    TraversalPool::Instance* const erased = pool.acquire(erasedRunId, rootId, TraversalInfo::Settings {});
    TraversalPool::Instance* const ended  = pool.acquire(endedRunId, rootId, TraversalInfo::Settings {});

    REQUIRE(erased != nullptr);
    REQUIRE(ended != nullptr);
    REQUIRE_FALSE(ended->logic.shouldTraverse());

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
