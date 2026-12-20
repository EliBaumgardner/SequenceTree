#include <ArsNovaUI/Canvas/CanvasIdentifiers.h>
#include <catch2/catch_test_macros.hpp>
#include <juce_data_structures/juce_data_structures.h>

import SequenceTree.Core;
import SequenceTree.Processor;
import SequenceTree.ProcessorTestSupport;
import std;

TEST_CASE("arrow length sets the connection duration, and moving a node retimes it", "[graph]")
{
    SequenceTreeAudioProcessor processor;

    GraphState& graph = processor.document.graphState;

    const int rootId  = createRoot(graph, 0, 0);
    const int childId = createChild(graph, rootId, 100, 0);

    const std::vector<int> movedIds { childId };

    const GraphSnapshot::NodeMap& built = rebuildAndPublish(processor);

    REQUIRE(built.find(NodeInfo::Id { rootId })->findConnection(NodeInfo::Id { childId }) != nullptr);

    CHECK(built.find(NodeInfo::Id { rootId })->findConnection(NodeInfo::Id { childId })->duration == 250);

    graph.setNodePosition(graph.getNode(childId), NodeInfo::Position { 200, 0, 25 }, nullptr);

    processor.rtGraphBuilder.updateDurationMaps(movedIds);

    const GraphSnapshot::NodeMap& moved = *processor.snapshots.getPublished()->globalNodes;

    CHECK(moved.find(NodeInfo::Id { rootId })->findConnection(NodeInfo::Id { childId })->duration == 500);
}

TEST_CASE("a node the build reaches through its second parent first still takes its first parent as its parent", "[graph]")
{
    SequenceTreeAudioProcessor processor;

    GraphState& graph = processor.document.graphState;

    const int rootId         = createRoot(graph, 0, 0);
    const int firstParentId  = createChild(graph, rootId, 100, 0);
    const int secondParentId = createChild(graph, rootId, 100, 200);
    const int sharedChildId  = createChild(graph, firstParentId, 200, 0);

    graph.connectNodes(secondParentId, sharedChildId, nullptr);

    const GraphSnapshot::NodeMap& built = rebuildAndPublish(processor);

    const int expectedParentId = graph.getNodeParent(sharedChildId).getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    REQUIRE(expectedParentId == firstParentId);
    REQUIRE(built.find(NodeInfo::Id { sharedChildId }) != nullptr);

    CHECK(built.find(NodeInfo::Id { sharedChildId })->parentId == NodeInfo::Id { firstParentId });
}

TEST_CASE("moving a node retimes the arrow to its alternative", "[graph]")
{
    SequenceTreeAudioProcessor processor;

    GraphState& graph = processor.document.graphState;

    const int rootId        = createRoot(graph, 0, 0);
    const int hostId        = createChild(graph, rootId, 100, 0);
    const int alternativeId = NodeFactory(graph, nullptr).createNode(hostId, ValueTreeIdentifiers::AlternativeNodeData, NodeInfo::Position { 100, 150, 25 }).getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    const std::vector<int> movedIds { hostId };

    ArrowInfo::Settings alternativeArrow;

    alternativeArrow.xBinding    = ArrowInfo::Binding::NoBind;
    alternativeArrow.yBinding    = ArrowInfo::Binding::DurationBind;

    ArrowBindingOps::setArrowInfo(graph.getConnection(hostId, alternativeId), alternativeArrow, nullptr);

    const std::optional<double> builtDuration = rebuildAndPublish(processor).find(NodeInfo::Id { alternativeId })->alternativeArrowDuration;

    graph.setNodePosition(graph.getNode(hostId), NodeInfo::Position { 100, -150, 25 }, nullptr);

    processor.rtGraphBuilder.updateDurationMaps(movedIds);

    const std::optional<double> movedDuration   = processor.snapshots.getPublished()->globalNodes->find(NodeInfo::Id { alternativeId })->alternativeArrowDuration;
    const std::optional<double> rebuiltDuration = rebuildAndPublish(processor).find(NodeInfo::Id { alternativeId })->alternativeArrowDuration;

    REQUIRE(rebuiltDuration != builtDuration);

    CHECK(movedDuration == rebuiltDuration);
}

TEST_CASE("moving a node retimes the arrow from every one of its parents", "[graph]")
{
    SequenceTreeAudioProcessor processor;

    GraphState& graph = processor.document.graphState;

    const int rootId         = createRoot(graph, 0, 0);
    const int firstParentId  = createChild(graph, rootId, 100, 0);
    const int secondParentId = createChild(graph, rootId, 100, 200);
    const int sharedChildId  = createChild(graph, firstParentId, 200, 0);

    const std::vector<int> movedIds { sharedChildId };

    graph.connectNodes(secondParentId, sharedChildId, nullptr);

    const GraphSnapshot::NodeMap& built = rebuildAndPublish(processor);

    REQUIRE(built.find(NodeInfo::Id { secondParentId })->findConnection(NodeInfo::Id { sharedChildId }) != nullptr);

    CHECK(built.find(NodeInfo::Id { firstParentId }) ->findConnection(NodeInfo::Id { sharedChildId })->duration == 250);
    CHECK(built.find(NodeInfo::Id { secondParentId })->findConnection(NodeInfo::Id { sharedChildId })->duration == 250);

    graph.setNodePosition(graph.getNode(sharedChildId), NodeInfo::Position { 300, 0, 25 }, nullptr);

    processor.rtGraphBuilder.updateDurationMaps(movedIds);

    const GraphSnapshot::NodeMap& moved = *processor.snapshots.getPublished()->globalNodes;

    CHECK(moved.find(NodeInfo::Id { firstParentId }) ->findConnection(NodeInfo::Id { sharedChildId })->duration == 500);
    CHECK(moved.find(NodeInfo::Id { secondParentId })->findConnection(NodeInfo::Id { sharedChildId })->duration == 500);
}

TEST_CASE("a child directly below its parent is a chord link and is never stepped into", "[graph]")
{
    SequenceTreeAudioProcessor processor;

    GraphState& graph = processor.document.graphState;

    const int storedRootId  = createRoot(graph, 0, 0);
    const int storedChordId = createChild(graph, storedRootId, 0, 100);

    const NodeInfo::Id rootId  { storedRootId };
    const NodeInfo::Id chordId { storedChordId };

    NodeRowSlab rows(NodeRowSlab::previewRowCapacity);

    TraversalLogic logic;

    const GraphSnapshot::NodeMap& nodes = rebuildAndPublish(processor);

    CHECK(nodes.find(rootId)->findConnection(chordId)->duration == 0);

    logic.childSelector.nodeState.bind(rows, 0);

    logic.reset(rootId, TraversalInfo::Settings {});
    logic.begin(nodes, rootId, 0);

    for (int step = 0; step < 8; ++step) {
        CHECK(logic.handleNodeEvent(nodes).enteredId != chordId);
    }
}

TEST_CASE("a created child inherits its parent's limits", "[graph]")
{
    SequenceTreeAudioProcessor processor;

    GraphState& graph = processor.document.graphState;

    const int rootId   = createRoot(graph, 0, 0);
    const int parentId = createChild(graph, rootId, 100, 0);

    juce::ValueTree parent = graph.getNode(parentId);

    parent.setProperty(ValueTreeIdentifiers::CountLimit,       3, nullptr);
    parent.setProperty(ValueTreeIdentifiers::SwitchCountLimit, 2, nullptr);

    const int childId = createChild(graph, parentId, 200, 0);

    const GraphSnapshot::NodeMap& nodes = rebuildAndPublish(processor);

    CHECK(nodes.find(NodeInfo::Id { childId })->countLimit       == 3);
    CHECK(nodes.find(NodeInfo::Id { childId })->switchCountLimit == 2);
}

TEST_CASE("every node property in the table is set on creation or inherited exactly as its row says", "[graph][properties]")
{
    GraphState graph;

    const int rootId = createRoot(graph, 0, 0);

    for (const NodePropertyTable::Row& row : NodePropertyTable::rows) {
        if (row.isSetOnCreation) {
            CHECK(graph.getNode(rootId).hasProperty(row.identifier));
            CHECK(static_cast<int>(graph.getNode(rootId).getProperty(row.identifier)) == row.initialValue);
        }
    }

    for (const NodePropertyTable::Row& row : NodePropertyTable::rows) {
        const int changedValue = row.initialValue + 3;

        if (row.isInheritedByChild) {
            graph.getNode(rootId).setProperty(row.identifier, changedValue, nullptr);
        }
    }

    const int childId = createChild(graph, rootId, 100, 0);

    for (const NodePropertyTable::Row& row : NodePropertyTable::rows) {
        const int childValue = graph.getNode(childId).getProperty(row.identifier, -999);

        if (row.isInheritedByChild) {
            CHECK(childValue == row.initialValue + 3);
        }
        else if (row.isSetOnCreation) {
            CHECK(childValue == row.initialValue);
        }
    }
}

TEST_CASE("only a note node's arrow into another tree's root is a root connection", "[graph][connection]")
{
    SequenceTreeAudioProcessor processor;

    GraphState& graph = processor.document.graphState;

    const int rootId        = createRoot(graph, 0, 0);
    const int nodeId        = createChild(graph, rootId, 100, 0);
    const int foreignRootId = createRoot(graph, 0, 400);

    const juce::ValueTree modulatorRoot = NodeFactory(graph, nullptr).createModulatorNode(NodeInfo::Kind::ModulatorRoot, nodeId, NodeInfo::Position { 100, 200, 25 });

    const int modulatorRootId = modulatorRoot.getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    const juce::ValueTree modulator = NodeFactory(graph, nullptr).createModulatorNode(NodeInfo::Kind::Modulator, modulatorRootId, NodeInfo::Position { 200, 200, 25 });

    const int modulatorId = modulator.getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    const juce::ValueTree alternativeModulator = NodeFactory(graph, nullptr).createModulatorNode(NodeInfo::Kind::AlternativeModulator, modulatorId, NodeInfo::Position { 200, 300, 25 });

    const int alternativeModulatorId = alternativeModulator.getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    CHECK(graph.connectsToOtherTreeRoot(nodeId, foreignRootId));

    CHECK_FALSE(graph.connectsToOtherTreeRoot(nodeId, rootId));
    CHECK_FALSE(graph.connectsToOtherTreeRoot(modulatorRootId, foreignRootId));
    CHECK_FALSE(graph.connectsToOtherTreeRoot(modulatorId, foreignRootId));
    CHECK_FALSE(graph.connectsToOtherTreeRoot(alternativeModulatorId, foreignRootId));
}

TEST_CASE("moving a pitch-bound node transposes around the pitch last typed", "[graph][pitch]")
{
    SequenceTreeAudioProcessor processor;

    GraphState& graph = processor.document.graphState;

    const int rootId  = createRoot(graph, 0, 0);
    const int childId = createChild(graph, rootId, 100, 0);

    juce::ValueTree childNote = graph.getMidiNotes(childId).getChildWithName(ValueTreeIdentifiers::MidiNoteData);

    REQUIRE(childNote.isValid());

    const int startPitch = childNote.getProperty(ValueTreeIdentifiers::MidiPitch);

    graph.setNodePosition(graph.getNode(childId), NodeInfo::Position { 100, -100, 25 }, nullptr);

    CHECK(static_cast<int>(childNote.getProperty(ValueTreeIdentifiers::MidiPitch)) == startPitch + 1);

    childNote.setProperty(ValueTreeIdentifiers::MidiPitch, 70, nullptr);

    graph.setNodePosition(graph.getNode(childId), NodeInfo::Position { 100, 0, 25 }, nullptr);

    CHECK(static_cast<int>(childNote.getProperty(ValueTreeIdentifiers::MidiPitch)) == 69);

    const GraphSnapshot::NodeMap& nodes = rebuildAndPublish(processor);

    REQUIRE_FALSE(nodes.find(NodeInfo::Id { childId })->notes.empty());

    CHECK(nodes.find(NodeInfo::Id { childId })->notes.front().pitch == 69);
}

TEST_CASE("a node's parent is found through a chain of traversal flags", "[graph]")
{
    SequenceTreeAudioProcessor processor;

    GraphState& graph = processor.document.graphState;

    const int rootId = createRoot(graph, 0, 0);
    const int noteId = createChild(graph, rootId, 100, 0);

    const juce::ValueTree firstFlag = NodeFactory(graph, nullptr).createTraversalFlagNode(noteId, NodeInfo::Position { 200, 0, 25 });

    const int firstFlagId = firstFlag.getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    const juce::ValueTree secondFlag = NodeFactory(graph, nullptr).createTraversalFlagNode(firstFlagId, NodeInfo::Position { 300, 0, 25 });

    const int secondFlagId = secondFlag.getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    CHECK(static_cast<int>(graph.getNodeParent(secondFlagId).getProperty(ArsNovaUI::CanvasIdentifiers::Id)) == noteId);
    CHECK(static_cast<int>(graph.getNodeParent(firstFlagId).getProperty(ArsNovaUI::CanvasIdentifiers::Id))  == noteId);
    CHECK(static_cast<int>(graph.getNodeParent(noteId).getProperty(ArsNovaUI::CanvasIdentifiers::Id))       == rootId);

    CHECK_FALSE(graph.getNodeParent(rootId).isValid());
}
