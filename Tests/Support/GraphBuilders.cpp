module SequenceTree.ProcessorTestSupport;

import "JuceKit/JuceProcessor.h";
import "JuceKit/Catch2.h";
import JuceKit.Core;

int createRoot(GraphState& graph, int x, int y)
{
    NodeFactory(graph, JuceKit::Edit::untracked).createRootNode(NodeInfo::Position { x, y, nodeRadius });

    const juce::ValueTree root = graph.nodeMap.getChild(graph.nodeMap.getNumChildren() - 1);

    REQUIRE(root.getType() == ValueTreeIdentifiers::RootNodeData);

    return root.getProperty(JuceKit::CanvasIdentifiers::Id);
}

int createChild(GraphState& graph, int parentId, int x, int y)
{
    const juce::ValueTree child = NodeFactory(graph, JuceKit::Edit::untracked).createNode(parentId, ValueTreeIdentifiers::NodeData, NodeInfo::Position { x, y, nodeRadius });

    return child.getProperty(JuceKit::CanvasIdentifiers::Id);
}

void setNodePitch(GraphState& graph, int nodeId, int pitch)
{
    juce::ValueTree note = graph.getMidiNotes(nodeId).getChildWithName(ValueTreeIdentifiers::MidiNoteData);

    REQUIRE(note.isValid());

    note.setProperty(ValueTreeIdentifiers::MidiPitch, pitch, nullptr);
}
