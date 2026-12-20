#include <catch2/catch_test_macros.hpp>

import SequenceTree.Core;
import SequenceTree.CoreTestSupport;
import std;

TEST_CASE("a chain plays in order and loops back to the root", "[traversal]")
{
    const VisitedIds expected { 1, 2, 3, 1, 2, 3, 1 };

    CHECK(walkPrimary(chainShape(), 1, 6) == expected);
}

TEST_CASE("the largest count limit that divides the parent count wins", "[traversal]")
{
    const VisitedIds expected { 1, 2, 1, 3, 1, 2, 1, 3 };

    CHECK(walkPrimary(countLimitShape(), 1, 7) == expected);
}

TEST_CASE("a switch count holds the parent on that child for that many visits", "[traversal]")
{
    const VisitedIds expected { 1, 3, 1, 2, 1, 2, 1, 2, 1, 3, 1, 2 };

    CHECK(walkPrimary(switchCountShape(), 1, 11) == expected);
}

TEST_CASE("a sub loop replays its subtree before returning to the root", "[traversal]")
{
    const VisitedIds expected { 1, 2, 3, 2, 3, 1, 2, 3, 2, 3, 1 };

    CHECK(walkPrimary(subLoopShape(), 1, 10) == expected);
}

TEST_CASE("a sub loop inside another repeats on its own before the outer one repeats", "[traversal]")
{
    GraphSnapshot::Node outer = makeNode(2, 1, NodeInfo::Kind::Node, 1, { 3 });
    GraphSnapshot::Node inner = makeNode(3, 2, NodeInfo::Kind::Node, 1, { 4 });

    outer.subLoopCountLimit = 2;
    inner.subLoopCountLimit = 2;

    const GraphSnapshot::NodeMap nodes = makeMap({
        makeNode(1, std::nullopt, NodeInfo::Kind::Root, 1, { 2 }),
        outer,
        inner,
        makeNode(4, 3, NodeInfo::Kind::Node, 1, {})
    });

    const VisitedIds expected { 1, 2, 3, 4, 3, 4, 2, 3, 4, 3, 4, 1 };

    CHECK(walkPrimary(nodes, 1, 11) == expected);
}

TEST_CASE("a sub loop's repeats do not use up the root's loop limit", "[traversal]")
{
    const GraphSnapshot::NodeMap nodes = subLoopShape();

    const VisitedIds expected { 1, 2, 3, 2, 3, 1, 2, 3, 2, 3, std::nullopt };

    NodeRowSlab rows(ownRowCapacity);

    TraversalLogic logic;

    VisitedIds visited;

    logic.childSelector.nodeState.bind(rows, 0);

    logic.reset(NodeInfo::Id { 1 }, TraversalInfo::Settings {});
    logic.begin(nodes, NodeInfo::Id { 1 }, 2);

    visited.push_back(visitedId(logic.primary.target));

    for (std::size_t step = 1; step < expected.size(); ++step) {
        visited.push_back(visitedId(logic.handleNodeEvent(nodes).enteredId));
    }

    CHECK(visited == expected);
}

TEST_CASE("a root that enters its own group still plays only its loop limit's passes", "[traversal]")
{
    GraphSnapshot::Node root = makeNode(1, std::nullopt, NodeInfo::Kind::Root, 1, {});

    root.encapsulationEntryId = NodeInfo::Id { 1 };
    root.subLoopCountLimit    = 2;

    const GraphSnapshot::NodeMap nodes = makeMap({ root });

    using Kind = TraversalLogic::StepResult::Kind;

    const std::vector<Kind> expected { Kind::LoopedToRoot, Kind::Ended };

    NodeRowSlab rows(ownRowCapacity);

    TraversalLogic logic;

    std::vector<Kind> kinds;

    logic.childSelector.nodeState.bind(rows, 0);

    logic.reset(NodeInfo::Id { 1 }, TraversalInfo::Settings {});
    logic.begin(nodes, NodeInfo::Id { 1 }, 2);

    for (std::size_t step = 0; step < expected.size(); ++step) {
        kinds.push_back(logic.handleNodeEvent(nodes).kind);
    }

    CHECK(kinds == expected);
}

TEST_CASE("a sub loop's repeats rotate the repeated node's alternatives", "[traversal]")
{
    const VisitedIds expected { 1, 2, 3, 2, 10, 3, 1, 2, 3, 2, 10, 3, 1 };

    CHECK(walkPrimary(subLoopWithAlternativeShape(), 1, 10) == expected);
}

TEST_CASE("a spent trigger limit makes the child ineligible", "[traversal]")
{
    const VisitedIds expected { 1, 2, 1, 2, 1, 1, 1 };

    CHECK(walkPrimary(triggerLimitShape(), 1, 6) == expected);
}

TEST_CASE("zero duration and disabled arrows are never taken", "[traversal]")
{
    GraphSnapshot::Node root = makeNode(1, std::nullopt, NodeInfo::Kind::Root, 1, { 2, 3, 4 });

    root.connections[0].duration = 0;

    root.connections[1].disabledTraversals.push_back(TraversalInfo::Key {});

    const GraphSnapshot::NodeMap nodes = makeMap({
        root,
        makeNode(2, 1, NodeInfo::Kind::Node, 1, {}),
        makeNode(3, 1, NodeInfo::Kind::Node, 1, {}),
        makeNode(4, 1, NodeInfo::Kind::Node, 1, {})
    });

    const VisitedIds expected { 1, 4, 1, 4, 1 };

    CHECK(walkPrimary(nodes, 1, 4) == expected);
}

TEST_CASE("the graph loop limit ends the traversal", "[traversal]")
{
    const GraphSnapshot::NodeMap nodes = makeMap({
        makeNode(1, std::nullopt, NodeInfo::Kind::Root, 1, { 2 }),
        makeNode(2, 1, NodeInfo::Kind::Node,     1, {})
    });

    using Kind = TraversalLogic::StepResult::Kind;

    const std::vector<Kind> expected { Kind::Advanced, Kind::LoopedToRoot, Kind::Advanced, Kind::Ended, Kind::Ended };

    NodeRowSlab rows(ownRowCapacity);

    TraversalLogic logic;

    std::vector<Kind> kinds;

    logic.childSelector.nodeState.bind(rows, 0);

    logic.reset(NodeInfo::Id { 1 }, TraversalInfo::Settings {});
    logic.begin(nodes, NodeInfo::Id { 1 }, 2);

    for (std::size_t step = 0; step < expected.size(); ++step) {
        kinds.push_back(logic.handleNodeEvent(nodes).kind);
    }

    CHECK(kinds == expected);

    CHECK_FALSE(logic.shouldTraverse());
}

TEST_CASE("alternatives rotate from the host through each alternative and back", "[traversal]")
{
    const VisitedIds expected { 1, 2, 1, 2, 10, 1, 2, 11, 1, 2, 1, 2, 10, 1, 2, 11, 1 };

    CHECK(walkPrimary(alternativeShape(1), 1, 12) == expected);
}

TEST_CASE("an alternative's count limit voices it on every multiple of that many host visits", "[traversal]")
{
    GraphSnapshot::Node host        = makeNode(2, 1, NodeInfo::Kind::Node, 1, { 10 });
    GraphSnapshot::Node alternative = makeNode(10, 2, NodeInfo::Kind::Alternative, 2, {});

    host.alternativeRootId = NodeInfo::Id { 10 };
    alternative.alternativeRootId = NodeInfo::Id { 10 };

    const GraphSnapshot::NodeMap nodes = makeMap({
        makeNode(1, std::nullopt, NodeInfo::Kind::Root, 1, { 2 }),
        host,
        alternative
    });

    const VisitedIds expected { 1, 2, 1, 2, 10, 1, 2, 1, 2, 10, 1, 2, 1, 2, 10 };

    CHECK(walkPrimary(nodes, 1, 11) == expected);
}

TEST_CASE("an alternative's switch count holds only that alternative", "[traversal]")
{
    const VisitedIds expected { 1, 2, 1, 2, 10, 1, 2, 10, 1, 2, 10, 1, 2, 11, 1, 2, 1, 2, 10, 1 };

    CHECK(walkPrimary(alternativeShape(3), 1, 14) == expected);
}

TEST_CASE("an alternative leaves its host's switch hold on its children intact", "[traversal]")
{
    const VisitedIds expected { 1, 2, 4, 1, 2, 10, 3, 1, 2, 3, 1, 2, 10, 3, 1, 2, 4 };

    CHECK(walkPrimary(hostHoldWithAlternativeShape(), 1, 14) == expected);
}

TEST_CASE("an encapsulated group replays from its entry before leaving through its exit", "[traversal]")
{
    const VisitedIds expected { 1, 2, 3, 2, 3, 4, 1, 2, 3, 2, 3, 4, 1 };

    CHECK(walkPrimary(encapsulationShape(), 1, 12) == expected);
}

TEST_CASE("the largest dangling arrow limit that divides the count wins", "[traversal]")
{
    GraphSnapshot::Node node;

    node.danglingArrows.push_back({ 500, 1, {} });
    node.danglingArrows.push_back({ 500, 2, {} });
    node.danglingArrows.push_back({ 0,   4, {} });
    node.danglingArrows.push_back({ 500, 3, { TraversalInfo::Key {} } });

    CHECK(TraversalRule::selectDanglingArrow(node, 1, TraversalInfo::Key {}) == 0);
    CHECK(TraversalRule::selectDanglingArrow(node, 2, TraversalInfo::Key {}) == 1);
    CHECK(TraversalRule::selectDanglingArrow(node, 3, TraversalInfo::Key {}) == 0);
    CHECK(TraversalRule::selectDanglingArrow(node, 4, TraversalInfo::Key {}) == 1);
    CHECK(TraversalRule::selectDanglingArrow(node, 3, TraversalInfo::Key { 1, 0 }) == 3);
}

TEST_CASE("advancing two steps skips the node in between without counting it", "[traversal]")
{
    const GraphSnapshot::NodeMap nodes = makeMap({
        makeNode(1, std::nullopt, NodeInfo::Kind::Root, 1, { 2 }),
        makeNode(2, 1, NodeInfo::Kind::Node,     1, { 3 }),
        makeNode(3, 2, NodeInfo::Kind::Node,     1, { 4 }),
        makeNode(4, 3, NodeInfo::Kind::Node,     1, {})
    });

    NodeRowSlab rows(ownRowCapacity);

    TraversalLogic logic;

    logic.childSelector.nodeState.bind(rows, 0);

    logic.reset(NodeInfo::Id { 1 }, TraversalInfo::Settings {});
    logic.begin(nodes, NodeInfo::Id { 1 }, 0);

    const TraversalLogic::StepResult skipped = logic.handleNodeEvent(nodes, 2);

    CHECK(skipped.leftId == NodeInfo::Id { 1 });
    CHECK(skipped.enteredId == NodeInfo::Id { 3 });
    CHECK(logic.childSelector.nodeState.get(NodeStateSlot::Count, NodeInfo::Id { 1 }) == 1);
    CHECK(logic.childSelector.nodeState.get(NodeStateSlot::Count, NodeInfo::Id { 2 }) == 0);
    CHECK(logic.handleNodeEvent(nodes).enteredId == NodeInfo::Id { 4 });
}

TEST_CASE("once every row is taken, a count the table holds no row for reads as having reached its limit, and a node it names still reads as none", "[traversal]")
{
    constexpr int onlyRow  = 1;
    constexpr int rowOwner = 0;

    constexpr NodeInfo::Id keptNodeId  { 1 };
    constexpr NodeInfo::Id rowlessId   { 2 };
    constexpr NodeInfo::Id untouchedId { 3 };

    NodeRowSlab rows(onlyRow);

    NodeStateTable table;

    table.bind(rows, rowOwner);

    const int keptCount    = table.increment(NodeStateSlot::SubRootCount, keptNodeId);
    const int rowlessCount = table.increment(NodeStateSlot::SubRootCount, rowlessId);

    CHECK(keptCount == 1);
    CHECK(rowlessCount == NodeStateTable::limitReachedCount);
    CHECK(table.get(NodeStateSlot::Trigger, untouchedId) == NodeStateTable::limitReachedCount);
    CHECK(table.getChoice(NodeChoiceSlot::LastNode, untouchedId) == std::nullopt);
    CHECK(table.get(NodeStateSlot::SubRootCount, keptNodeId) == keptCount);

    table.clear();

    CHECK(table.get(NodeStateSlot::Trigger, untouchedId) == 0);
}
