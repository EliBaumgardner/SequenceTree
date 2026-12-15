#pragma once

#include <algorithm>
#include <memory>
#include <vector>

#include "ArrowInfo.h"
#include "NodeInfo.h"
#include "OrnamentInfo.h"
#include "TraversalInfo.h"

/*
    The copy of the graph that the audio thread plays from. The audio thread cannot read the
    document, so the graph is copied on the message thread into plain structs of numbers and lists:
    each node with its limits, notes, traversals and ornament steps, and each arrow with its
    duration, the share of it the note sounds for, and whether it jumps to another tree.

    RTGraphBuilder makes these from the graph store, and AudioSnapshotPublisher hands them to
    playback inside the snapshot it publishes.
*/

namespace GraphSnapshot
{

struct Note {

    static constexpr int fallbackValue = 63;

    int pitch       = 0;
    int velocity    = 0;
    int duration    = 0;
    int midiChannel = 1;
};

struct Connection {

    int childId = 0;

    double duration = -1;

    double durationRatio = ArrowInfo::defaultDurationRatio;

    bool isTreeJump  = false;
    bool isCrossRoot = false;
    bool isSynced    = true;

    std::vector<TraversalInfo::Key> disabledTraversals;
};

struct Node {

    [[nodiscard]] const Connection* findConnection(int childId) const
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

        int targetId = -1;

        bool removesTraversal = false;
    };


    NodeInfo::Kind nodeType = NodeInfo::Kind::Node;

    int nodeID                   = 0;
    int parentId                 = 0;
    int graphID                  = 0;
    int alternativeRootId        = -1;
    int encapsulationEntryId     = -1;

    int modulatorPitchOffset     = 0;

    double alternativeArrowDuration      = -1.0;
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

    int startRootId = -1;

    static constexpr auto idOf = [](const std::shared_ptr<const Node>& node) noexcept [[clang::nonblocking]] { return node->nodeID; };

    [[nodiscard]] const Node* find(int nodeId) const noexcept [[clang::nonblocking]]
    {
        const auto position = std::ranges::lower_bound(sortedById, nodeId, {}, idOf);

        if (position == sortedById.end() || (*position)->nodeID != nodeId) {
            return nullptr;
        }

        return position->get();
    }
};

}
