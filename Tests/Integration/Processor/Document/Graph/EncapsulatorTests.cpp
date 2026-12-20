#include <ArsNovaUI/Canvas/CanvasIdentifiers.h>
#include <catch2/catch_test_macros.hpp>
#include <juce_data_structures/juce_data_structures.h>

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

    const juce::ValueTree encapsulator = NodeFactory(graph, nullptr).createEncapsulator(memberIds);

    const int encapsulatorId = encapsulator.getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    graph.removeNode(encapsulatorId, nullptr);

    const GraphSnapshot::NodeMap& nodes = rebuildAndPublish(processor);

    CHECK_FALSE(graph.getNode(encapsulatorId).isValid());
    CHECK_FALSE(graph.getNode(firstId).isValid());
    CHECK_FALSE(graph.getNode(lastId).isValid());
    CHECK_FALSE(graph.getConnection(rootId, firstId).isValid());

    CHECK(graph.getNode(afterId).isValid());
    CHECK(graph.parentIdsOf.count(firstId) == 0);
    CHECK(graph.parentIdsOf.count(lastId)  == 0);
    CHECK(graph.parentIdsOf.count(afterId) == 0);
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

    const juce::ValueTree encapsulator = NodeFactory(graph, nullptr).createEncapsulator(memberIds);

    const int encapsulatorId = encapsulator.getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    CHECK(graph.encapsulation.memberIds(encapsulatorId) == std::vector<int> { firstId, lastId });

    graph.encapsulation.dissolve(encapsulatorId, nullptr);

    const GraphSnapshot::NodeMap& nodes = rebuildAndPublish(processor);

    REQUIRE(graph.getNode(firstId).isValid());
    REQUIRE(graph.getNode(lastId).isValid());

    CHECK_FALSE(graph.getNode(encapsulatorId).isValid());
    CHECK_FALSE(graph.getNode(firstId).hasProperty(ValueTreeIdentifiers::EncapsulatorId));
    CHECK_FALSE(graph.getNode(lastId).hasProperty(ValueTreeIdentifiers::EncapsulatorId));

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

    const juce::ValueTree encapsulator = NodeFactory(graph, nullptr).createEncapsulator(memberIds);

    const int encapsulatorId = encapsulator.getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    graph.removeNode(memberId, nullptr);

    CHECK_FALSE(graph.getNode(encapsulatorId).isValid());
}
