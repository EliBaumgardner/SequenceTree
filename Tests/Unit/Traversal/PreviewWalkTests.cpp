#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <vector>

import SequenceTree.Core;
import SequenceTree.CoreTestSupport;

TEST_CASE("a preview at count N takes the child the live walk takes on its Nth visit", "[traversal][preview]")
{
    const GraphSnapshot::NodeMap nodes = countLimitShape();

    const std::vector<int> live = walkPrimary(nodes, 1, 7);

    for (int visit = 1; visit <= 4; ++visit) {
        const std::vector<int> expected { 1, live[static_cast<std::size_t>(visit * 2 - 1)] };

        CHECK(walkPreview(nodes, 1, -1, visit) == expected);
    }
}

TEST_CASE("a preview at count N voices the alternative the live walk voices on its Nth visit", "[traversal][preview]")
{
    const GraphSnapshot::NodeMap nodes = alternativeShape(1);

    NodeRowSlab rows(ownRowCapacity);

    TraversalLogic live;

    std::vector<int> liveHostVisits;

    live.childSelector.nodeState.bind(rows, 0);

    live.reset(1, TraversalInfo::Settings {});
    live.begin(nodes, 1, 0);

    for (int step = 0; step < maxPreviewSteps && liveHostVisits.size() < 5; ++step) {
        const TraversalLogic::StepResult result = live.handleNodeEvent(nodes);

        if (result.enteredId == 2) {
            liveHostVisits.push_back(result.enteredAlternativeId);
        }
    }

    REQUIRE(liveHostVisits.size() == 5);

    for (int visit = 1; visit <= 5; ++visit) {
        const int liveAlternative = liveHostVisits[static_cast<std::size_t>(visit - 1)];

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
    const GraphSnapshot::NodeMap nodes = chainShape();

    const std::vector<int> expected { 1, 2, 3 };

    NodeRowSlab rows(ownRowCapacity);

    TraversalLogic logic;

    logic.childSelector.nodeState.bind(rows, 0);

    logic.reset(1, TraversalInfo::Settings {});
    logic.mode = TraversalMode::Preview;
    logic.beginPreview(nodes, 1, -1);

    CHECK_FALSE(logic.handleNodeEvent(nodes).pushCounts);

    CHECK(walkPreview(nodes, 1, -1, 1) == expected);
}

TEST_CASE("a preview at count 1 claims a count row only for the node it starts on, so previews of a large graph keep their rows for the nodes they visit", "[traversal][preview]")
{
    constexpr int startNodeRows = 1;

    const GraphSnapshot::NodeMap nodes = countLimitShape();

    NodeRowSlab rows(NodeRowSlab::previewRowCapacity);

    TraversalLogic logic;

    logic.childSelector.nodeState.bind(rows, 0);

    logic.reset(1, TraversalInfo::Settings {});
    logic.mode = TraversalMode::Preview;
    logic.beginPreview(nodes, 1, -1);

    CHECK(rows.rowsInUse == startNodeRows);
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

TEST_CASE("a repeating preview returns to the node it started on within one tree, not to the root", "[traversal][preview]")
{
    const GraphSnapshot::NodeMap nodes = chainShape();

    const std::vector<int> expected { 2, 3, 2, 3, 2, 3, 2 };

    NodeRowSlab rows(ownRowCapacity);

    TraversalLogic logic;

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

TEST_CASE("a repeating preview returns to the node it started on after a traversal arrow into another tree", "[traversal][preview]")
{
    GraphSnapshot::Node leaving     = makeNode(2, 1, NodeInfo::Kind::Node, 1, { 5 });
    GraphSnapshot::Node root        = makeNode(1, 0, NodeInfo::Kind::Root, 1, { 2 });
    GraphSnapshot::Node foreignRoot = makeNode(5, 0, NodeInfo::Kind::Root, 1, { 6 });
    GraphSnapshot::Node foreignLeaf = makeNode(6, 5, NodeInfo::Kind::Node, 1, {});

    leaving.connections[0].isTreeJump = true;
    root.graphID                      = 1;
    leaving.graphID                   = 1;
    foreignRoot.graphID               = 5;
    foreignLeaf.graphID               = 5;

    const GraphSnapshot::NodeMap nodes = makeMap({ root, leaving, foreignRoot, foreignLeaf });

    const std::vector<int> expected { 2, 5, 6, 2, 5, 6, 2 };

    NodeRowSlab rows(ownRowCapacity);

    TraversalLogic logic;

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

TEST_CASE("a repeating preview given a loop limit of 1 mid walk ends at the end of the pass", "[traversal][preview]")
{
    const GraphSnapshot::NodeMap nodes = chainShape();

    const std::vector<int> expected { 2, 3, 2, 3 };

    NodeRowSlab rows(ownRowCapacity);

    TraversalLogic logic;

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
