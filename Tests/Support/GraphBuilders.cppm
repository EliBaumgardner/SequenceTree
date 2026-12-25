export module SequenceTree.ProcessorTestSupport:GraphBuilders;

import "JuceKit/JuceProcessor.h";
import SequenceTree.Core;
import SequenceTree.Processor;
import std;

/*
    The GraphBuilders helpers create test graphs with the same defaults and inheritance as nodes
    drawn in the editor. With the default timing, placing a child directly below its parent forms
    a chord, while a horizontal gap makes the notes play in sequence.
*/

export constexpr int nodeRadius = 25;

export int createRoot (GraphState& graph, int x, int y);
export int createChild(GraphState& graph, int parentId, int x, int y);

export void setNodePitch(GraphState& graph, int nodeId, int pitch);
