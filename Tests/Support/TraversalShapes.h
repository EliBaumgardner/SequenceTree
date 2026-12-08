#pragma once

#include "Core/Model/GraphSnapshot.h"
#include "Core/Model/NodeInfo.h"

#include <vector>

/*
    The hand-built node maps the JUCE-free traversal tests walk. Each shape is the smallest tree
    that shows one traversal mechanic, built straight as the published snapshot so a test needs no
    document, and any node tree can be mirrored into the same shape of modulators so the node walk
    and the modulator walk can be compared step by step.

    A hand-built node takes a sub-loop and a switch count limit of 1, as the document gives every
    new node; a node left at zero would arm a sub-loop on every visit.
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
