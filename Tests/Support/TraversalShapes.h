#pragma once

#include "Core/Model/GraphSnapshot.h"
#include "Core/Model/NodeInfo.h"

#include <vector>

/*
    Traversal tests use these small GraphSnapshot::NodeMap examples to exercise one path choice at
    a time without constructing a plugin document. The mirrorAsModulators function builds the same
    connections with modulator nodes so a test can compare the two walks step by step.
*/

GraphSnapshot::Node makeNode(int id, int parentId, NodeInfo::Kind type, int countLimit, const std::vector<int>& childIds);

GraphSnapshot::NodeMap makeMap           (const std::vector<GraphSnapshot::Node>& nodes);
GraphSnapshot::NodeMap mirrorAsModulators(const GraphSnapshot::NodeMap& tree);

GraphSnapshot::NodeMap chainShape                  ();
GraphSnapshot::NodeMap countLimitShape             ();
GraphSnapshot::NodeMap switchCountShape            ();
GraphSnapshot::NodeMap subLoopShape                ();
GraphSnapshot::NodeMap subLoopWithAlternativeShape ();
GraphSnapshot::NodeMap triggerLimitShape           ();
GraphSnapshot::NodeMap alternativeShape            (int firstAlternativeSwitchLimit);
GraphSnapshot::NodeMap hostHoldWithAlternativeShape();
GraphSnapshot::NodeMap encapsulationShape          ();
GraphSnapshot::NodeMap stepIntoTreeShape           (int foreignLoopLimit);
GraphSnapshot::NodeMap alternativeShapeWithTreeJump(int jumpOwnerId, int foreignRootLimit);

GraphSnapshot::NodeMap weightedShape    ();
GraphSnapshot::NodeMap weightedShapeWith(int firstProbability, int secondProbability);
