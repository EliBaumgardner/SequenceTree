#include "Support/GraphBuilders.h"

#include <catch2/catch_test_macros.hpp>

#include "Processor/Document/Graph/NodeFactory.h"
#include "Processor/Document/Schema/ValueTreeIdentifiers.h"
#include <ArsNovaUI/Canvas/CanvasIdentifiers.h>

int createRoot(GraphState& graph, int x, int y)
{
    NodeFactory(graph, nullptr).createRootNode(NodeInfo::Position { x, y, nodeRadius });

    const juce::ValueTree root = graph.nodeMap.getChild(graph.nodeMap.getNumChildren() - 1);

    REQUIRE(root.getType() == ValueTreeIdentifiers::RootNodeData);

    return root.getProperty(ArsNovaUI::CanvasIdentifiers::Id);
}

int createChild(GraphState& graph, int parentId, int x, int y)
{
    const juce::ValueTree child = NodeFactory(graph, nullptr).createNode(parentId, ValueTreeIdentifiers::NodeData, NodeInfo::Position { x, y, nodeRadius });

    return child.getProperty(ArsNovaUI::CanvasIdentifiers::Id);
}

void setNodePitch(GraphState& graph, int nodeId, int pitch)
{
    juce::ValueTree note = graph.getMidiNotes(nodeId).getChildWithName(ValueTreeIdentifiers::MidiNoteData);

    REQUIRE(note.isValid());

    note.setProperty(ValueTreeIdentifiers::MidiPitch, pitch, nullptr);
}
