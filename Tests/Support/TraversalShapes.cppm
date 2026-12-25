export module SequenceTree.CoreTestSupport:TraversalShapes;

import SequenceTree.Core;
import std;

/*
    The graphs in TraversalShapes isolate branch choices, repeats and loops for playback tests. A
    test can give a melody and a modulator identical paths to check whether the same rules lead to
    the same sequence of nodes.
*/

export GraphSnapshot::Node makeNode(int id, std::optional<int> parentId, NodeInfo::Kind type, int countLimit, const std::vector<int>& childIds);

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
