#include <catch2/catch_test_macros.hpp>

#include "Processor/PluginProcessor.h"
#include "Processor/Document/Graph/GraphState.h"
#include "Processor/Document/Schema/ValueTreeIdentifiers.h"
#include <ArsNovaUI/Canvas/CanvasIdentifiers.h>
#include "Processor/Document/Graph/NodeFactory.h"
#include "Support/ProcessorHarness.h"
#include "Support/GraphBuilders.h"

#include <vector>

TEST_CASE("undo and redo keep the node index, parent links and published graph in step", "[graph][undo]")
{
    SequenceTreeAudioProcessor processor;

    GraphState& graph = processor.document.graphState;

    juce::UndoManager undoManager;

    const int rootId = createRoot(graph, 0, 0);

    undoManager.beginNewTransaction();

    const juce::ValueTree child = NodeFactory(graph, &undoManager).createNode(rootId, ValueTreeIdentifiers::NodeData, NodeInfo::Position { 100, 0, 25 });

    const int childId = child.getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    const std::vector<int> rootOnly { rootId };

    undoManager.beginNewTransaction();

    graph.removeNode(childId, &undoManager);

    CHECK_FALSE(graph.getNode(childId).isValid());
    CHECK_FALSE(graph.getConnection(rootId, childId).isValid());

    CHECK(graph.parentIdsOf.count(childId) == 0);
    CHECK(rebuildAndPublish(processor).find(childId) == nullptr);

    undoManager.undo();

    REQUIRE(graph.getNode(childId).isValid());

    CHECK(graph.getConnection(rootId, childId).isValid());
    CHECK(graph.parentIdsOf[childId] == rootOnly);
    CHECK(rebuildAndPublish(processor).find(childId) != nullptr);

    undoManager.undo();

    CHECK_FALSE(graph.getNode(childId).isValid());

    CHECK(graph.parentIdsOf.count(childId) == 0);

    undoManager.redo();

    CHECK(graph.getNode(childId).isValid());
    CHECK(graph.parentIdsOf[childId] == rootOnly);

    undoManager.redo();

    CHECK_FALSE(graph.getNode(childId).isValid());

    CHECK(graph.parentIdsOf.count(childId) == 0);
}

TEST_CASE("undoing a move restores the arrow's duration and keeps the move redoable", "[graph][undo]")
{
    SequenceTreeAudioProcessor processor;

    GraphState&        graph       = processor.document.graphState;
    juce::UndoManager& undoManager = processor.document.undoManager;

    const int rootId  = createRoot(graph, 0, 0);
    const int childId = createChild(graph, rootId, 100, 0);

    juce::ValueTree connection = graph.getConnection(rootId, childId);

    undoManager.beginNewTransaction();

    connection.setProperty(ValueTreeIdentifiers::ArrowDuration, 700, &undoManager);

    undoManager.beginNewTransaction();

    graph.setNodePosition(graph.getNode(childId), NodeInfo::Position { 200, 0, 25 }, &undoManager);

    CHECK(static_cast<int>(connection.getProperty(ValueTreeIdentifiers::ArrowDuration)) == ArrowInfo::noDurationOverride);

    processor.rtGraphBuilder.handleUpdateNowIfNeeded();

    undoManager.undo();

    processor.rtGraphBuilder.handleUpdateNowIfNeeded();

    REQUIRE(undoManager.canRedo());

    CHECK(graph.getNodePosition(childId).xPosition == 100);
    CHECK(static_cast<int>(connection.getProperty(ValueTreeIdentifiers::ArrowDuration)) == 700);
    CHECK(processor.snapshots.getPublished()->globalNodes->find(rootId)->findConnection(childId)->duration == 700);

    undoManager.redo();

    processor.rtGraphBuilder.handleUpdateNowIfNeeded();

    CHECK(graph.getNodePosition(childId).xPosition == 200);
    CHECK(static_cast<int>(connection.getProperty(ValueTreeIdentifiers::ArrowDuration)) == ArrowInfo::noDurationOverride);
    CHECK(processor.snapshots.getPublished()->globalNodes->find(rootId)->findConnection(childId)->duration == 500);
}
