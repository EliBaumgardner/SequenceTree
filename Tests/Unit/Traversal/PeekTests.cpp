#include <catch2/catch_test_macros.hpp>

import SequenceTree.Core;
import SequenceTree.CoreTestSupport;
import std;

TEST_CASE("the peeked target is the node the walk enters next", "[traversal]")
{
    GraphSnapshot::Node heldOnSecondCount = makeNode(2, 1, NodeInfo::Kind::Node, 2, {});

    heldOnSecondCount.switchCountLimit = 3;

    const GraphSnapshot::NodeMap countGap = makeMap({
        makeNode(1, std::nullopt, NodeInfo::Kind::Root, 1, { 2, 3 }),
        heldOnSecondCount,
        makeNode(3, 1, NodeInfo::Kind::Node,     3, {})
    });

    const int steps = 64;

    for (const GraphSnapshot::NodeMap& nodes : { countGap, switchCountShape(), hostHoldWithAlternativeShape(), alternativeShape(3), encapsulationShape() }) {
        NodeRowSlab rows(ownRowCapacity);

        TraversalLogic logic;

        VisitedIds peekedTargets;
        VisitedIds enteredTargets;

        logic.childSelector.nodeState.bind(rows, 0);

        logic.reset(NodeInfo::Id { 1 }, TraversalInfo::Settings {});
        logic.begin(nodes, NodeInfo::Id { 1 }, 0);

        for (int step = 0; step < steps; ++step) {
            const GraphSnapshot::Node* const peeked = logic.peekNextTarget(nodes);

            const TraversalLogic::StepResult result = logic.handleNodeEvent(nodes);

            std::optional<NodeInfo::Id> peekedId;

            if (result.kind != TraversalLogic::StepResult::Kind::Advanced) {
                continue;
            }

            if (peeked != nullptr) {
                peekedId = peeked->nodeID;
            }

            peekedTargets.push_back(visitedId(peekedId));
            enteredTargets.push_back(visitedId(result.enteredId));
        }

        CHECK(peekedTargets == enteredTargets);
    }
}

TEST_CASE("peeking at the next target leaves the walk unchanged", "[traversal]")
{
    GraphSnapshot::Node heldOnSecondCount = makeNode(2, 1, NodeInfo::Kind::Node, 2, {});
    GraphSnapshot::Node heldOnTie         = makeNode(2, 1, NodeInfo::Kind::Node, 1, {});

    heldOnSecondCount.switchCountLimit = 3;
    heldOnTie        .switchCountLimit = 3;

    const GraphSnapshot::NodeMap countGap = makeMap({
        makeNode(1, std::nullopt, NodeInfo::Kind::Root, 1, { 2, 3 }),
        heldOnSecondCount,
        makeNode(3, 1, NodeInfo::Kind::Node,     3, {})
    });

    const GraphSnapshot::NodeMap tiedLimits = makeMap({
        makeNode(1, std::nullopt, NodeInfo::Kind::Root, 1, { 2, 3 }),
        heldOnTie,
        makeNode(3, 1, NodeInfo::Kind::Node,     1, {})
    });

    const int steps = 64;

    for (const GraphSnapshot::NodeMap& nodes : { countGap, tiedLimits, switchCountShape(),
                                  alternativeShapeWithTreeJump(10, 1), alternativeShapeWithTreeJump(2, 2) }) {
        NodeRowSlab rows(ownRowCapacity);

        TraversalLogic stepped;
        TraversalLogic peeked;

        VisitedIds steppedWalk;
        VisitedIds peekedWalk;

        int owner = 0;

        for (TraversalLogic* logic : { &stepped, &peeked }) {
            logic->childSelector.nodeState.bind(rows, owner++);

            logic->reset(NodeInfo::Id { 1 }, TraversalInfo::Settings {});
            logic->begin(nodes, NodeInfo::Id { 1 }, 0);
        }

        for (int step = 0; step < steps; ++step) {
            peeked.peekNextTarget(nodes);

            steppedWalk.push_back(visitedId(stepped.handleNodeEvent(nodes).enteredId));
            steppedWalk.push_back(stepped.childSelector.nodeState.get(NodeStateSlot::Count, NodeInfo::Id { 1 }));
            peekedWalk.push_back(visitedId(peeked.handleNodeEvent(nodes).enteredId));
            peekedWalk .push_back(peeked.childSelector.nodeState.get(NodeStateSlot::Count, NodeInfo::Id { 1 }));
        }

        CHECK(peekedWalk == steppedWalk);
    }
}
