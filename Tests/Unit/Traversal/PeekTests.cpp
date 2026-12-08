#include <catch2/catch_test_macros.hpp>

#include "Core/Traversal/TraversalLogic.h"
#include "Support/TraversalShapes.h"
#include "Support/TraversalWalks.h"

#include <vector>

TEST_CASE("the peeked target is the node the walk enters next", "[traversal]")
{
    GraphSnapshot::Node heldOnSecondCount = makeNode(2, 1, NodeInfo::Kind::Node, 2, {});

    heldOnSecondCount.switchCountLimit = 3;

    const GraphSnapshot::NodeMap countGap = makeMap({
        makeNode(1, 0, NodeInfo::Kind::Root, 1, { 2, 3 }),
        heldOnSecondCount,
        makeNode(3, 1, NodeInfo::Kind::Node,     3, {})
    });

    const int steps = 64;

    for (const GraphSnapshot::NodeMap& nodes : { countGap, switchCountShape(), hostHoldWithAlternativeShape(), alternativeShape(3), encapsulationShape() }) {
        NodeRowSlab rows(ownRowCapacity);

        TraversalLogic logic;

        std::vector<int> peekedTargets;
        std::vector<int> enteredTargets;

        logic.childSelector.nodeState.bind(rows, 0);

        logic.reset(1, TraversalInfo::Settings {});
        logic.begin(nodes, 1, 0);

        for (int step = 0; step < steps; ++step) {
            const GraphSnapshot::Node* const peeked = logic.peekNextTarget(nodes);

            const TraversalLogic::StepResult result = logic.handleNodeEvent(nodes);

            int peekedId = -1;

            if (result.kind != TraversalLogic::StepResult::Kind::Advanced) {
                continue;
            }

            if (peeked != nullptr) {
                peekedId = peeked->nodeID;
            }

            peekedTargets.push_back(peekedId);
            enteredTargets.push_back(result.enteredId);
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
        makeNode(1, 0, NodeInfo::Kind::Root, 1, { 2, 3 }),
        heldOnSecondCount,
        makeNode(3, 1, NodeInfo::Kind::Node,     3, {})
    });

    const GraphSnapshot::NodeMap tiedLimits = makeMap({
        makeNode(1, 0, NodeInfo::Kind::Root, 1, { 2, 3 }),
        heldOnTie,
        makeNode(3, 1, NodeInfo::Kind::Node,     1, {})
    });

    const int steps = 64;

    for (const GraphSnapshot::NodeMap& nodes : { countGap, tiedLimits, switchCountShape(),
                                  alternativeShapeWithTreeJump(10, 1), alternativeShapeWithTreeJump(2, 2) }) {
        NodeRowSlab rows(ownRowCapacity);

        TraversalLogic stepped;
        TraversalLogic peeked;

        std::vector<int> steppedWalk;
        std::vector<int> peekedWalk;

        int owner = 0;

        for (TraversalLogic* logic : { &stepped, &peeked }) {
            logic->childSelector.nodeState.bind(rows, owner++);

            logic->reset(1, TraversalInfo::Settings {});
            logic->begin(nodes, 1, 0);
        }

        for (int step = 0; step < steps; ++step) {
            peeked.peekNextTarget(nodes);

            steppedWalk.push_back(stepped.handleNodeEvent(nodes).enteredId);
            steppedWalk.push_back(stepped.childSelector.nodeState.get(NodeStateSlot::Count, 1));
            peekedWalk .push_back(peeked.handleNodeEvent(nodes).enteredId);
            peekedWalk .push_back(peeked.childSelector.nodeState.get(NodeStateSlot::Count, 1));
        }

        CHECK(peekedWalk == steppedWalk);
    }
}
