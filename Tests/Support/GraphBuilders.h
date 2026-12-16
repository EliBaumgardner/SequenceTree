#pragma once

#include "Processor/Document/Graph/GraphState.h"

/*
    Graph integration tests use createRoot and createChild to build nodes through the same
    NodeFactory as the graph editor. The coordinates determine arrow lengths, so the positions a
    test chooses also affect playback timing when an arrow controls duration.
*/

constexpr int nodeRadius = 25;

int createRoot (GraphState& graph, int x, int y);
int createChild(GraphState& graph, int parentId, int x, int y);

void setNodePitch(GraphState& graph, int nodeId, int pitch);
