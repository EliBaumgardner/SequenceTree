module;

#include <cstddef>
#include <vector>

export module SequenceTree.CoreTestSupport:TraversalShapes;

import SequenceTree.Core;

/*
    Traversal tests use these small GraphSnapshot::NodeMap examples to exercise one path choice at
    a time without constructing a plugin document. The mirrorAsModulators function builds the same
    connections with modulator nodes so a test can compare the two walks step by step.
*/

export GraphSnapshot::Node makeNode(int id, int parentId, NodeInfo::Kind type, int countLimit, const std::vector<int>& childIds);

export GraphSnapshot::NodeMap makeMap           (const std::vector<GraphSnapshot::Node>& nodes);
export GraphSnapshot::NodeMap mirrorAsModulators(const GraphSnapshot::NodeMap& tree);

export GraphSnapshot::NodeMap chainShape                  ();
export GraphSnapshot::NodeMap countLimitShape             ();
export GraphSnapshot::NodeMap switchCountShape            ();
export GraphSnapshot::NodeMap subLoopShape                ();
export GraphSnapshot::NodeMap subLoopWithAlternativeShape ();
export GraphSnapshot::NodeMap triggerLimitShape           ();
export GraphSnapshot::NodeMap alternativeShape            (int firstAlternativeSwitchLimit);
export GraphSnapshot::NodeMap hostHoldWithAlternativeShape();
export GraphSnapshot::NodeMap encapsulationShape          ();
export GraphSnapshot::NodeMap stepIntoTreeShape           (int foreignLoopLimit);
export GraphSnapshot::NodeMap alternativeShapeWithTreeJump(int jumpOwnerId, int foreignRootLimit);

export GraphSnapshot::NodeMap weightedShape    ();
export GraphSnapshot::NodeMap weightedShapeWith(int firstProbability, int secondProbability);
