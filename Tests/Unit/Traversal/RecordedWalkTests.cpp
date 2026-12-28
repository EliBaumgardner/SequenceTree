import "JuceKit/Catch2.h";
import SequenceTree.Core;
import SequenceTree.CoreTestSupport;
import std;

static GraphSnapshot::NodeMap seededTree(unsigned int seed)
{
    constexpr unsigned int smallestNodeCount = 8;
    constexpr unsigned int nodeCountSpread   = 5;
    constexpr unsigned int largestCountLimit = 3;

    std::mt19937 draw(seed);

    const int nodeCount = static_cast<int>(smallestNodeCount + draw() % nodeCountSpread);

    std::vector<std::optional<int>> parentIds { std::nullopt, std::nullopt };
    std::vector<std::vector<int>>   childIds(static_cast<std::size_t>(nodeCount) + 1);

    std::vector<GraphSnapshot::Node> nodes;

    for (int nodeId = 2; nodeId <= nodeCount; ++nodeId) {
        const unsigned int olderNodeCount = static_cast<unsigned int>(nodeId - 1);

        const int parentId = static_cast<int>(1 + draw() % olderNodeCount);

        parentIds.push_back(parentId);

        childIds[static_cast<std::size_t>(parentId)].push_back(nodeId);
    }

    for (int nodeId = 1; nodeId <= nodeCount; ++nodeId) {
        const std::size_t nodeIndex = static_cast<std::size_t>(nodeId);

        const int countLimit = static_cast<int>(1 + draw() % largestCountLimit);

        NodeInfo::Kind kind = NodeInfo::Kind::Node;

        if (nodeId == 1) {
            kind = NodeInfo::Kind::Root;
        }

        nodes.push_back(makeNode(nodeId, parentIds[nodeIndex], kind, countLimit, childIds[nodeIndex]));
    }

    return makeMap(nodes);
}

TEST_CASE("four seeded trees with count limits of one to three walk the sequences recorded from them", "[traversal][recorded]")
{
    constexpr int stepCount = 40;

    const std::array<unsigned int, 4> seeds { 11, 23, 37, 59 };

    const std::array<VisitedIds, 4> recorded { {
        { 1, 3, 6, 7, 1, 2, 9, 1, 3, 6, 7, 1, 2, 5, 1, 3, 4, 1, 2, 9, 1, 3, 6, 7, 1, 2, 5, 1, 3, 6, 7, 1, 2, 9, 1, 3, 4, 1, 2, 5, 1 },
        { 1, 2, 4, 1, 3, 5, 9, 1, 2, 7, 1, 3, 6, 1, 2, 4, 1, 3, 5, 9, 1, 2, 7, 1, 3, 6, 1, 2, 4, 1, 3, 5, 9, 1, 2, 7, 8, 1, 3, 6, 1 },
        { 1, 2, 1, 5, 1, 6, 1, 5, 7, 1, 6, 1, 3, 1, 2, 8, 1, 5, 1, 2, 4, 1, 5, 7, 1, 2, 8, 1, 3, 1, 2, 1, 5, 1, 2, 4, 9, 1, 3, 1, 6 },
        { 1, 1, 2, 11, 1, 8, 1, 6, 1, 1, 8, 1, 1, 2, 3, 4, 1, 8, 1, 6, 1, 1, 8, 1, 1, 6, 1, 8, 1, 9, 10, 1, 1, 8, 1, 1, 2, 7, 1, 8, 1 },
    } };

    for (std::size_t tree = 0; tree < seeds.size(); ++tree) {
        CAPTURE(seeds[tree]);

        CHECK(walkPrimary(seededTree(seeds[tree]), 1, stepCount) == recorded[tree]);
    }
}
