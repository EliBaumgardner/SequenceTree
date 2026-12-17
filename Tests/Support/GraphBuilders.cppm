export module SequenceTree.ProcessorTestSupport:GraphBuilders;

import SequenceTree.Core;
import SequenceTree.Libraries;
import SequenceTree.Processor;
import SequenceTree.Standard;

/*
    Graph integration tests use createRoot and createChild to build nodes through the same
    NodeFactory as the graph editor. The coordinates determine arrow lengths, so the positions a
    test chooses also affect playback timing when an arrow controls duration.
*/

export constexpr int nodeRadius = 25;

export int createRoot (GraphState& graph, int x, int y);
export int createChild(GraphState& graph, int parentId, int x, int y);

export void setNodePitch(GraphState& graph, int nodeId, int pitch);
