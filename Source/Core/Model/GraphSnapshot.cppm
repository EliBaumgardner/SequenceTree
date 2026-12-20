export module SequenceTree.Core:GraphSnapshot;

import std;

import :ArrowInfo;
import :NodeInfo;
import :OrnamentInfo;
import :TraversalInfo;

/*
    GraphSnapshot describes the nodes and connections that playback can read without accessing the
    editable document. Each connection already contains the timing information needed to follow
    the arrow.

    RTGraphBuilder builds the graph on the message thread. AudioSnapshotPublisher publishes the
    graph with the traversal script so the audio thread can read both together.
*/

export namespace GraphSnapshot
{

struct Note {

    static constexpr int fallbackValue = 63;

    int pitch       = 0;
    int velocity    = 0;
    int duration    = 0;
    int midiChannel = 1;
};

struct Connection {

    NodeInfo::Id childId {};

    std::optional<double> duration {};

    double durationRatio = ArrowInfo::defaultDurationRatio;

    bool isTreeJump  = false;
    bool isCrossRoot = false;
    bool isSynced    = true;

    std::vector<TraversalInfo::Key> disabledTraversals;
};

struct Node {

    [[nodiscard]] const Connection* findConnection(NodeInfo::Id childId) const noexcept [[clang::nonblocking]]
    {
        for (const Connection& connection : connections) {
            if (connection.childId == childId) {
                return &connection;
            }
        }

        return nullptr;
    }

    struct DanglingArrow
    {
        double duration = 0.0;

        int countLimit = 1;

        std::vector<TraversalInfo::Key> disabledTraversals;

        double durationRatio = ArrowInfo::defaultDurationRatio;
    };

    struct TraversalFlag
    {
        TraversalInfo::Settings traversal;

        std::optional<NodeInfo::Id> targetId {};

        bool removesTraversal = false;
    };

    NodeInfo::Kind nodeType = NodeInfo::Kind::Node;

    NodeInfo::Id nodeID  {};
    NodeInfo::Id graphID {};

    std::optional<NodeInfo::Id> parentId {};
    std::optional<NodeInfo::Id> alternativeRootId {};
    std::optional<NodeInfo::Id> encapsulationEntryId {};

    int modulatorPitchOffset = 0;

    std::optional<double> alternativeArrowDuration {};

    double alternativeArrowDurationRatio = ArrowInfo::defaultDurationRatio;

    int countLimit       = 0;
    int switchCountLimit = 0;

    int subLoopCountLimit = 0;
    int graphLoopLimit    = 0;

    int triggerLimit = 0;

    int repeatValue = 1;
    int probability = NodeInfo::maximumProbability;

    TraversalFlag flag;

    std::vector<TraversalInfo::Settings> traversals;
    std::vector<Note>                    notes;
    std::vector<Connection>              connections;
    std::vector<DanglingArrow>           danglingArrows;
    std::vector<OrnamentInfo::Step>      ornament;
};

struct NodeMap {

    std::vector<std::shared_ptr<const Node>> sortedById;

    std::optional<NodeInfo::Id> startRootId {};

    static constexpr auto idOf = [](const std::shared_ptr<const Node>& node) noexcept [[clang::nonblocking]] { return node->nodeID; };

    [[nodiscard]] const Node* find(std::optional<NodeInfo::Id> nodeId) const noexcept [[clang::nonblocking]]
    {
        if (! nodeId.has_value()) {
            return nullptr;
        }

        const auto position = std::ranges::lower_bound(sortedById, *nodeId, {}, idOf);

        if (position == sortedById.end() || (*position)->nodeID != *nodeId) {
            return nullptr;
        }

        return position->get();
    }
};

}
