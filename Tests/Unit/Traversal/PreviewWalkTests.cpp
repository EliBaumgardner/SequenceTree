import "Support/Catch2.h";
import SequenceTree.Core;
import SequenceTree.CoreTestSupport;
import std;

TEST_CASE("a preview at count N takes the child the live walk takes on its Nth visit", "[traversal][preview]")
{
    const GraphSnapshot::NodeMap nodes = countLimitShape();

    const VisitedIds live = walkPrimary(nodes, 1, 7);

    for (int visit = 1; visit <= 4; ++visit) {
        const VisitedIds expected { 1, live[static_cast<std::size_t>(visit * 2 - 1)] };

        CHECK(walkPreview(nodes, 1, std::nullopt, visit) == expected);
    }
}

TEST_CASE("a preview at count N voices the alternative the live walk voices on its Nth visit", "[traversal][preview]")
{
    const GraphSnapshot::NodeMap nodes = alternativeShape(1);

    NodeRowSlab rows(ownRowCapacity);

    TraversalLogic live;

    VisitedIds liveHostVisits;

    live.childSelector.nodeState.bind(rows, 0);

    live.reset(NodeInfo::Id { 1 }, TraversalInfo::Settings {});
    live.begin(nodes, NodeInfo::Id { 1 }, 0);

    for (int step = 0; step < maxPreviewSteps && liveHostVisits.size() < 5; ++step) {
        const TraversalLogic::StepResult result = live.handleNodeEvent(nodes);

        if (result.enteredId == NodeInfo::Id { 2 }) {
            liveHostVisits.push_back(visitedId(result.enteredAlternativeId));
        }
    }

    REQUIRE(liveHostVisits.size() == 5);

    for (int visit = 1; visit <= 5; ++visit) {
        const std::optional<int> liveAlternative = liveHostVisits[static_cast<std::size_t>(visit - 1)];

        VisitedIds expected { 2 };

        if (liveAlternative.has_value()) {
            expected.push_back(liveAlternative);
        }

        CHECK(walkPreview(nodes, 2, std::nullopt, visit) == expected);
    }
}

TEST_CASE("a preview that works out its counts over several blocks starts as one that does it at once, and visits no more nodes than a block allows", "[traversal][preview]")
{
    constexpr int visitCount     = 40;
    constexpr int visitsPerBlock = 7;
    constexpr int plentyOfVisits = 100000;
    constexpr int comparedSteps  = 6;

    const GraphSnapshot::NodeMap nodes = alternativeShape(1);

    NodeRowSlab rows      (ownRowCapacity);
    NodeRowSlab pacedRows (ownRowCapacity);

    TraversalLogic atOnce;
    TraversalLogic paced;

    int visitsLeft   = plentyOfVisits;
    int blocksWaited = 0;

    atOnce.childSelector.nodeState.bind(rows, 0);
    paced .childSelector.nodeState.bind(pacedRows, 0);

    for (TraversalLogic* const logic : { &atOnce, &paced }) {
        logic->reset(NodeInfo::Id { 1 }, TraversalInfo::Settings {});
        logic->mode              = TraversalMode::Preview;
        logic->previewVisitCount = visitCount;
        logic->beginPreview(nodes, NodeInfo::Id { 1 }, std::nullopt);
    }

    REQUIRE(atOnce.continueSeeding(nodes, visitsLeft));

    visitsLeft = visitsPerBlock;

    while (! paced.continueSeeding(nodes, visitsLeft)) {
        REQUIRE(visitsLeft == 0);

        visitsLeft = visitsPerBlock;

        ++blocksWaited;
    }

    CHECK(blocksWaited > 1);

    for (int step = 0; step < comparedSteps; ++step) {
        const TraversalLogic::StepResult expected = atOnce.handleNodeEvent(nodes);
        const TraversalLogic::StepResult entered  = paced.handleNodeEvent(nodes);

        CHECK(entered.enteredId            == expected.enteredId);
        CHECK(entered.enteredAlternativeId == expected.enteredAlternativeId);
    }
}

TEST_CASE("a preview started on an alternative voices it on its host", "[traversal][preview]")
{
    const VisitedIds expected { 2, 11 };

    CHECK(walkPreview(alternativeShape(1), 2, 11, 1) == expected);
}

TEST_CASE("a preview ends at its leaf and pushes no counts", "[traversal][preview]")
{
    const GraphSnapshot::NodeMap nodes = chainShape();

    const VisitedIds expected { 1, 2, 3 };

    NodeRowSlab rows(ownRowCapacity);

    TraversalLogic logic;

    logic.childSelector.nodeState.bind(rows, 0);

    logic.reset(NodeInfo::Id { 1 }, TraversalInfo::Settings {});
    logic.mode = TraversalMode::Preview;
    logic.beginPreview(nodes, NodeInfo::Id { 1 }, std::nullopt);

    CHECK_FALSE(logic.handleNodeEvent(nodes).pushCounts);

    CHECK(walkPreview(nodes, 1, std::nullopt, 1) == expected);
}

TEST_CASE("a preview at count 1 claims a count row only for the node it starts on, so previews of a large graph keep their rows for the nodes they visit", "[traversal][preview]")
{
    constexpr int startNodeRows = 1;

    const GraphSnapshot::NodeMap nodes = countLimitShape();

    NodeRowSlab rows(NodeRowSlab::previewRowCapacity);

    TraversalLogic logic;

    logic.childSelector.nodeState.bind(rows, 0);

    logic.reset(NodeInfo::Id { 1 }, TraversalInfo::Settings {});
    logic.mode = TraversalMode::Preview;
    logic.beginPreview(nodes, NodeInfo::Id { 1 }, std::nullopt);

    CHECK(rows.rowsInUse == startNodeRows);
}

TEST_CASE("a preview plays each sub loop once and walks on", "[traversal][preview]")
{
    SECTION("sub loop") {
        const VisitedIds expected { 1, 2, 3 };

        CHECK(walkPreview(subLoopShape(), 1, std::nullopt, 1) == expected);
    }

    SECTION("encapsulated group") {
        const VisitedIds expected { 1, 2, 3, 4 };

        CHECK(walkPreview(encapsulationShape(), 1, std::nullopt, 1) == expected);
    }
}

TEST_CASE("a repeating preview returns to the node it started on within one tree, not to the root", "[traversal][preview]")
{
    const GraphSnapshot::NodeMap nodes = chainShape();

    const VisitedIds expected { 2, 3, 2, 3, 2, 3, 2 };

    NodeRowSlab rows(ownRowCapacity);

    TraversalLogic logic;

    VisitedIds visited;

    logic.childSelector.nodeState.bind(rows, 0);

    logic.reset(NodeInfo::Id { 1 }, TraversalInfo::Settings {});
    logic.mode = TraversalMode::Preview;
    logic.beginPreview(nodes, NodeInfo::Id { 2 }, std::nullopt);

    logic.repeatPreview(true);

    visited.push_back(visitedId(logic.primary.target));

    for (int step = 0; step < 6; ++step) {
        visited.push_back(visitedId(logic.handleNodeEvent(nodes).enteredId));
    }

    CHECK(visited == expected);
}

TEST_CASE("a repeating preview returns to the node it started on after a traversal arrow into another tree", "[traversal][preview]")
{
    GraphSnapshot::Node leaving     = makeNode(2, 1, NodeInfo::Kind::Node, 1, { 5 });
    GraphSnapshot::Node root        = makeNode(1, std::nullopt, NodeInfo::Kind::Root, 1, { 2 });
    GraphSnapshot::Node foreignRoot = makeNode(5, std::nullopt, NodeInfo::Kind::Root, 1, { 6 });
    GraphSnapshot::Node foreignLeaf = makeNode(6, 5, NodeInfo::Kind::Node, 1, {});

    leaving.connections[0].isTreeJump = true;
    root.graphID = NodeInfo::Id { 1 };
    leaving.graphID = NodeInfo::Id { 1 };
    foreignRoot.graphID = NodeInfo::Id { 5 };
    foreignLeaf.graphID = NodeInfo::Id { 5 };

    const GraphSnapshot::NodeMap nodes = makeMap({ root, leaving, foreignRoot, foreignLeaf });

    const VisitedIds expected { 2, 5, 6, 2, 5, 6, 2 };

    NodeRowSlab rows(ownRowCapacity);

    TraversalLogic logic;

    VisitedIds visited;

    logic.childSelector.nodeState.bind(rows, 0);

    logic.reset(NodeInfo::Id { 1 }, TraversalInfo::Settings {});
    logic.mode = TraversalMode::Preview;
    logic.beginPreview(nodes, NodeInfo::Id { 2 }, std::nullopt);

    logic.repeatPreview(true);

    visited.push_back(visitedId(logic.primary.target));

    for (int step = 0; step < 6; ++step) {
        visited.push_back(visitedId(logic.handleNodeEvent(nodes).enteredId));
    }

    CHECK(visited == expected);
    CHECK(logic.rootId == NodeInfo::Id { 1 });
}

TEST_CASE("a repeating preview given a loop limit of 1 mid walk ends at the end of the pass", "[traversal][preview]")
{
    const GraphSnapshot::NodeMap nodes = chainShape();

    const VisitedIds expected { 2, 3, 2, 3 };

    NodeRowSlab rows(ownRowCapacity);

    TraversalLogic logic;

    VisitedIds visited;

    logic.childSelector.nodeState.bind(rows, 0);

    logic.reset(NodeInfo::Id { 1 }, TraversalInfo::Settings {});
    logic.mode = TraversalMode::Preview;
    logic.beginPreview(nodes, NodeInfo::Id { 2 }, std::nullopt);

    logic.repeatPreview(true);

    visited.push_back(visitedId(logic.primary.target));

    for (int step = 0; step < 3; ++step) {
        visited.push_back(visitedId(logic.handleNodeEvent(nodes).enteredId));
    }

    logic.repeatPreview(false);

    CHECK(logic.handleNodeEvent(nodes).kind == TraversalLogic::StepResult::Kind::Ended);
    CHECK(visited == expected);
}
