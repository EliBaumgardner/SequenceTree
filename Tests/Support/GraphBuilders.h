#pragma once

#include "Processor/Document/Graph/GraphState.h"

/*
    How the integration tests put nodes into a graph: through the same factory the canvas uses, so
    a created node takes the defaults, inheritance and arrow a user's click would give it, and a
    test can then set the pitch the node plays.

    Positions are canvas coordinates; arrow length on the canvas becomes the connection's duration
    once the graph is published.
*/

constexpr int nodeRadius = 25;

int createRoot (GraphState& graph, int x, int y);
int createChild(GraphState& graph, int parentId, int x, int y);

void setNodePitch(GraphState& graph, int nodeId, int pitch);
