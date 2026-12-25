import "JuceKit/Catch2.h";
import SequenceTree.Core;
import SequenceTree.CoreTestSupport;
import std;

TEST_CASE("a negative probability walks like a probability of 0, as a node traversal and as a modulator walk", "[traversal][parity][probability]")
{
    const int steps = 24;

    const GraphSnapshot::NodeMap negative = weightedShapeWith(-30, 50);
    const GraphSnapshot::NodeMap zero     = weightedShapeWith(0, 50);

    CHECK(walkPrimary(negative, 1, steps) == walkPrimary(zero, 1, steps));
    CHECK(walkModulator(mirrorAsModulators(negative), 1, steps) == walkModulator(mirrorAsModulators(zero), 1, steps));
}

TEST_CASE("an alternative takes its own share of the visits to its host, wherever the host stands in the parent's draw", "[traversal][probability]")
{
    constexpr int steps    = 40000;
    constexpr int hostId   = 2;
    constexpr int voicedId = 10;

    constexpr double expectedShare = 0.3;
    constexpr double tolerance     = 0.02;

    const std::vector<int> hostFirst { hostId, 3 };
    const std::vector<int> hostLast  { 3, hostId };

    for (const std::vector<int>& childOrder : { hostFirst, hostLast }) {
        GraphSnapshot::Node host        = makeNode(hostId, 1, NodeInfo::Kind::Node, 1, { voicedId });
        GraphSnapshot::Node other       = makeNode(3, 1, NodeInfo::Kind::Node, 1, {});
        GraphSnapshot::Node alternative = makeNode(voicedId, hostId, NodeInfo::Kind::Alternative, 1, {});

        host.probability              = 30;
        other.probability             = 70;
        alternative.probability       = 30;
        host.alternativeRootId        = NodeInfo::Id { voicedId };
        alternative.alternativeRootId = NodeInfo::Id { voicedId };

        const GraphSnapshot::NodeMap nodes = makeMap({ makeNode(1, std::nullopt, NodeInfo::Kind::Root, 1, childOrder), host, other, alternative });

        const VisitedIds visited = walkPrimary(nodes, 1, steps);

        int draws  = 0;
        int voiced = 0;

        bool alternativeCanFollow = false;

        for (std::size_t index = 0; index + 1 < visited.size(); ++index) {
            if (visited[index] != hostId) {
                continue;
            }

            const bool isVoiced = visited[index + 1] == voicedId;

            draws  += static_cast<int>(alternativeCanFollow);
            voiced += static_cast<int>(isVoiced);

            alternativeCanFollow = ! isVoiced;
        }

        const double share = static_cast<double>(voiced) / draws;

        INFO("first child " << childOrder.front());

        CHECK(std::abs(share - expectedShare) < tolerance);
    }
}

TEST_CASE("a modulator takes its own share of the visits to its host, whichever child the walk takes next", "[traversal][probability]")
{
    constexpr int visits      = 20000;
    constexpr int likelyChild = 5;

    constexpr double expectedShare = 0.3;
    constexpr double tolerance     = 0.02;

    const NodeInfo::Id hostId { 1 };

    GraphSnapshot::Node unlikely  = makeNode(4, 1, NodeInfo::Kind::Node, 1, {});
    GraphSnapshot::Node likely    = makeNode(likelyChild, 1, NodeInfo::Kind::Node, 1, {});
    GraphSnapshot::Node modulator = makeNode(20, 1, NodeInfo::Kind::ModulatorRoot, 1, {});

    unlikely.probability  = 30;
    likely.probability    = 70;
    modulator.probability = 30;

    const GraphSnapshot::NodeMap nodes = makeMap({ makeNode(1, std::nullopt, NodeInfo::Kind::Root, 1, { 4, likelyChild, 20 }), unlikely, likely, modulator });

    NodeRowSlab rows(ownRowCapacity);

    TraversalLogic logic;

    int likelyVisits    = 0;
    int modulatedVisits = 0;

    logic.childSelector.nodeState.bind(rows, 0);

    logic.reset(hostId, TraversalInfo::Settings {});
    logic.begin(nodes, hostId, 0);

    for (int visit = 0; visit < visits; ++visit) {
        const bool isModulated = logic.mod.findActiveModulatorRoot(nodes, logic.childSelector, hostId).has_value();

        logic.handleNodeEvent(nodes);

        const bool tookLikely = logic.primary.target == NodeInfo::Id { likelyChild };

        likelyVisits    += static_cast<int>(tookLikely);
        modulatedVisits += static_cast<int>(tookLikely && isModulated);

        logic.handleNodeEvent(nodes);
    }

    const double share = static_cast<double>(modulatedVisits) / likelyVisits;

    CHECK(std::abs(share - expectedShare) < tolerance);
}

TEST_CASE("a traversal arrow with a probability of 0 is never followed, whether it moves the walk or starts another", "[traversal][probability]")
{
    constexpr int steps = 12;

    GraphSnapshot::Node leaving     = makeNode(2, 1, NodeInfo::Kind::Node, 1, { 5 });
    GraphSnapshot::Node foreignRoot = makeNode(5, std::nullopt, NodeInfo::Kind::Root, 1, {});

    NodeRowSlab rows(ownRowCapacity);

    TraversalLogic logic;

    BoundedList<NodeInfo::Id> spawned(TraversalLogic::maxCrossTreeTargets);

    foreignRoot.probability           = 0;
    leaving.connections[0].isTreeJump = true;

    const GraphSnapshot::Node root = makeNode(1, std::nullopt, NodeInfo::Kind::Root, 1, { 2 });

    const GraphSnapshot::NodeMap jumpNodes = makeMap({ root, leaving, foreignRoot });

    leaving.connections[0].isTreeJump  = false;
    leaving.connections[0].isCrossRoot = true;

    const GraphSnapshot::NodeMap crossRootNodes = makeMap({ root, leaving, foreignRoot });

    const VisitedIds visited = walkPrimary(jumpNodes, 1, steps);

    CHECK(std::ranges::find(visited, 5) == visited.end());

    logic.childSelector.nodeState.bind(rows, 0);

    logic.reset(NodeInfo::Id { 1 }, TraversalInfo::Settings {});
    logic.begin(crossRootNodes, NodeInfo::Id { 1 }, 0);

    for (int step = 0; step < steps; ++step) {
        logic.handleNodeEvent(crossRootNodes);

        logic.advanceCrossTreeCounts(crossRootNodes, spawned);

        CHECK(spawned.empty());
    }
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
