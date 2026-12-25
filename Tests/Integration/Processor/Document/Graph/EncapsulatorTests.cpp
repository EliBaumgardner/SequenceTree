import "JuceKit/JuceProcessor.h";
import "JuceKit/Catch2.h";
import JuceKit.Core;
import SequenceTree.Core;
import SequenceTree.Processor;
import SequenceTree.ProcessorTestSupport;
import std;

TEST_CASE("removing an encapsulator removes its members and every link to them", "[graph][encapsulation]")
{
    SequenceTreeAudioProcessor processor;

    GraphState& graph = processor.document.graphState;

    const int rootId  = createRoot(graph, 0, 0);
    const int firstId = createChild(graph, rootId, 100, 0);
    const int lastId  = createChild(graph, firstId, 200, 0);
    const int afterId = createChild(graph, lastId, 300, 0);

    const NodeInfo::Id firstNodeId { firstId };
    const NodeInfo::Id lastNodeId  { lastId };

    const std::vector<int> memberIds { firstId, lastId };

    const juce::ValueTree encapsulator = NodeFactory(graph, JuceKit::Edit::untracked).createEncapsulator(memberIds);

    const int encapsulatorId = encapsulator.getProperty(JuceKit::CanvasIdentifiers::Id);

    graph.removeNode(encapsulatorId, JuceKit::Edit::untracked);

    const GraphSnapshot::NodeMap& nodes = rebuildAndPublish(processor);

    CHECK_FALSE(graph.nodeIndex.find(encapsulatorId).isValid());
    CHECK_FALSE(graph.nodeIndex.find(firstId).isValid());
    CHECK_FALSE(graph.nodeIndex.find(lastId).isValid());
    CHECK_FALSE(graph.getConnection(rootId, firstId).isValid());

    CHECK(graph.nodeIndex.find(afterId).isValid());
    CHECK(graph.nodeIndex.parentIdsOf.count(firstId) == 0);
    CHECK(graph.nodeIndex.parentIdsOf.count(lastId)  == 0);
    CHECK(graph.nodeIndex.parentIdsOf.count(afterId) == 0);
    CHECK(nodes.find(firstNodeId) == nullptr);
    CHECK(nodes.find(lastNodeId)  == nullptr);
}

TEST_CASE("dissolving an encapsulator keeps its members and their arrows", "[graph][encapsulation]")
{
    SequenceTreeAudioProcessor processor;

    GraphState& graph = processor.document.graphState;

    const int rootId  = createRoot(graph, 0, 0);
    const int firstId = createChild(graph, rootId, 100, 0);
    const int lastId  = createChild(graph, firstId, 200, 0);

    const NodeInfo::Id firstNodeId { firstId };

    const std::vector<int> memberIds { firstId, lastId };

    const juce::ValueTree encapsulator = NodeFactory(graph, JuceKit::Edit::untracked).createEncapsulator(memberIds);

    const int encapsulatorId = encapsulator.getProperty(JuceKit::CanvasIdentifiers::Id);

    CHECK(graph.encapsulation.memberIds(encapsulatorId) == std::vector<int> { firstId, lastId });

    graph.encapsulation.dissolve(encapsulatorId, JuceKit::Edit::untracked);

    const GraphSnapshot::NodeMap& nodes = rebuildAndPublish(processor);

    REQUIRE(graph.nodeIndex.find(firstId).isValid());
    REQUIRE(graph.nodeIndex.find(lastId).isValid());

    CHECK_FALSE(graph.nodeIndex.find(encapsulatorId).isValid());
    CHECK_FALSE(graph.nodeIndex.find(firstId).hasProperty(ValueTreeIdentifiers::EncapsulatorId));
    CHECK_FALSE(graph.nodeIndex.find(lastId).hasProperty(ValueTreeIdentifiers::EncapsulatorId));

    CHECK(graph.getConnection(rootId, firstId).isValid());
    CHECK(graph.getConnection(firstId, lastId).isValid());
    CHECK(nodes.find(firstNodeId)->encapsulationEntryId == std::nullopt);
}

TEST_CASE("removing an encapsulator's last member dissolves it", "[graph][encapsulation]")
{
    SequenceTreeAudioProcessor processor;

    GraphState& graph = processor.document.graphState;

    const int rootId   = createRoot(graph, 0, 0);
    const int memberId = createChild(graph, rootId, 100, 0);

    const std::vector<int> memberIds { memberId };

    const juce::ValueTree encapsulator = NodeFactory(graph, JuceKit::Edit::untracked).createEncapsulator(memberIds);

    const int encapsulatorId = encapsulator.getProperty(JuceKit::CanvasIdentifiers::Id);

    graph.removeNode(memberId, JuceKit::Edit::untracked);

    CHECK_FALSE(graph.nodeIndex.find(encapsulatorId).isValid());
}
