import "JuceKit/JuceProcessor.h";
import "JuceKit/Catch2.h";
import JuceKit.Core;
import SequenceTree.Core;
import SequenceTree.Processor;
import SequenceTree.ProcessorTestSupport;
import std;

TEST_CASE("undo and redo keep the node index, parent links and published graph in step", "[graph][undo]")
{
    SequenceTreeAudioProcessor processor;

    GraphState& graph = processor.document.graphState;

    juce::UndoManager undoManager;

    const int rootId = createRoot(graph, 0, 0);

    undoManager.beginNewTransaction();

    const juce::ValueTree child = NodeFactory(graph, JuceKit::Edit::join(undoManager)).createNode(rootId, ValueTreeIdentifiers::NodeData, NodeInfo::Position { 100, 0, 25 });

    const int childId = child.getProperty(JuceKit::CanvasIdentifiers::Id);

    const std::vector<int> rootOnly { rootId };

    undoManager.beginNewTransaction();

    graph.removeNode(childId, JuceKit::Edit::join(undoManager));

    CHECK_FALSE(graph.nodeIndex.find(childId).isValid());
    CHECK_FALSE(graph.getConnection(rootId, childId).isValid());

    CHECK(graph.nodeIndex.parentIdsOf.count(childId) == 0);
    CHECK(rebuildAndPublish(processor).find(NodeInfo::Id { childId }) == nullptr);

    undoManager.undo();

    REQUIRE(graph.nodeIndex.find(childId).isValid());

    CHECK(graph.getConnection(rootId, childId).isValid());
    CHECK(graph.nodeIndex.parentIdsOf[childId] == rootOnly);
    CHECK(rebuildAndPublish(processor).find(NodeInfo::Id { childId }) != nullptr);

    undoManager.undo();

    CHECK_FALSE(graph.nodeIndex.find(childId).isValid());

    CHECK(graph.nodeIndex.parentIdsOf.count(childId) == 0);

    undoManager.redo();

    CHECK(graph.nodeIndex.find(childId).isValid());
    CHECK(graph.nodeIndex.parentIdsOf[childId] == rootOnly);

    undoManager.redo();

    CHECK_FALSE(graph.nodeIndex.find(childId).isValid());

    CHECK(graph.nodeIndex.parentIdsOf.count(childId) == 0);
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

    graph.setNodePosition(graph.nodeIndex.find(childId), NodeInfo::Position { 200, 0, 25 }, JuceKit::Edit::join(undoManager));

    CHECK(static_cast<int>(connection.getProperty(ValueTreeIdentifiers::ArrowDuration)) == ArrowInfo::noDurationOverride);

    processor.rtGraphBuilder.handleUpdateNowIfNeeded();

    undoManager.undo();

    processor.rtGraphBuilder.handleUpdateNowIfNeeded();

    REQUIRE(undoManager.canRedo());

    CHECK(graph.getNodePosition(childId).xPosition == 100);
    CHECK(static_cast<int>(connection.getProperty(ValueTreeIdentifiers::ArrowDuration)) == 700);
    CHECK(processor.snapshots.handOff.published->globalNodes->find(NodeInfo::Id { rootId })->findConnection(NodeInfo::Id { childId })->duration == 700);

    undoManager.redo();

    processor.rtGraphBuilder.handleUpdateNowIfNeeded();

    CHECK(graph.getNodePosition(childId).xPosition == 200);
    CHECK(static_cast<int>(connection.getProperty(ValueTreeIdentifiers::ArrowDuration)) == ArrowInfo::noDurationOverride);
    CHECK(processor.snapshots.handOff.published->globalNodes->find(NodeInfo::Id { rootId })->findConnection(NodeInfo::Id { childId })->duration == 500);
}
