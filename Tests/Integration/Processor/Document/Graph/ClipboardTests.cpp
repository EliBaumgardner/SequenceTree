#include <catch2/catch_test_macros.hpp>

#include "Processor/PluginProcessor.h"
#include "Processor/Document/Graph/Clipboard.h"
#include "Processor/Document/Graph/GraphState.h"
#include "Processor/Document/Schema/ValueTreeIdentifiers.h"
#include <ArsNovaUI/Canvas/CanvasIdentifiers.h>
#include "Processor/Document/Graph/NodeFactory.h"
#include "Support/GraphBuilders.h"

#include <vector>

TEST_CASE("a pasted pitch-bound arrow keeps its pitch offset, so moving the pasted child transposes it as it does the original", "[graph][pitch][clipboard]")
{
    SequenceTreeAudioProcessor processor;

    GraphState& graph = processor.document.graphState;

    Clipboard clipboard(graph, processor.document.undoManager);

    const int rootId  = createRoot(graph, 0, 0);
    const int childId = createChild(graph, rootId, 100, 0);

    const std::vector<int> copiedIds { rootId, childId };

    clipboard.copy(copiedIds);

    const std::vector<int> pastedIds = clipboard.pasteAt({ 600, 600 });

    int pastedChildId = 0;

    for (const int pastedId : pastedIds) {
        if (graph.getNode(pastedId).getType() != ValueTreeIdentifiers::RootNodeData) {
            pastedChildId = pastedId;
        }
    }

    const juce::ValueTree originalNote = graph.getMidiNotes(childId).getChildWithName(ValueTreeIdentifiers::MidiNoteData);
    const juce::ValueTree pastedNote   = graph.getMidiNotes(pastedChildId).getChildWithName(ValueTreeIdentifiers::MidiNoteData);

    REQUIRE(pastedIds.size() == 2);
    REQUIRE(pastedChildId != 0);
    REQUIRE(originalNote.isValid());
    REQUIRE(pastedNote.isValid());

    const int originalStartPitch = originalNote.getProperty(ValueTreeIdentifiers::MidiPitch);
    const int pastedStartPitch   = pastedNote.getProperty(ValueTreeIdentifiers::MidiPitch);

    NodeInfo::Position originalMoved = graph.getNodePosition(childId);
    NodeInfo::Position pastedMoved   = graph.getNodePosition(pastedChildId);

    originalMoved.yPosition -= 100;
    pastedMoved.yPosition   -= 100;

    graph.setNodePosition(graph.getNode(childId), originalMoved, nullptr);
    graph.setNodePosition(graph.getNode(pastedChildId), pastedMoved, nullptr);

    const int originalEndPitch = originalNote.getProperty(ValueTreeIdentifiers::MidiPitch);
    const int pastedEndPitch   = pastedNote.getProperty(ValueTreeIdentifiers::MidiPitch);
    const int originalShift    = originalEndPitch - originalStartPitch;
    const int pastedShift      = pastedEndPitch - pastedStartPitch;

    REQUIRE(originalShift != 0);

    CHECK(pastedShift == originalShift);
}

TEST_CASE("copying a group node brings its members, and copying one member copies only that node", "[graph][clipboard][encapsulation]")
{
    SequenceTreeAudioProcessor processor;

    GraphState& graph = processor.document.graphState;

    Clipboard clipboard(graph, processor.document.undoManager);

    const int rootId   = createRoot(graph, 0, 0);
    const int firstId  = createChild(graph, rootId, 100, 0);
    const int secondId = createChild(graph, firstId, 200, 0);
    const int thirdId  = createChild(graph, secondId, 300, 0);

    const std::vector<int> memberIds    { firstId, secondId, thirdId };
    const std::vector<int> copiedMember { secondId };

    const juce::ValueTree encapsulator = NodeFactory(graph, nullptr).createEncapsulator(memberIds);

    const int encapsulatorId = encapsulator.getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    const std::vector<int> copiedGroup { encapsulatorId };

    clipboard.copy(copiedMember);

    const std::vector<int> pastedMember = clipboard.pasteAt({ 600, 600 });

    REQUIRE(pastedMember.size() == 1);

    CHECK(graph.getNode(pastedMember.front()).getType() != ValueTreeIdentifiers::EncapsulatorData);

    clipboard.copy(copiedGroup);

    const std::vector<int> pastedGroup = clipboard.pasteAt({ 900, 900 });

    int pastedEncapsulators = 0;

    for (const int pastedId : pastedGroup) {
        if (graph.getNode(pastedId).getType() == ValueTreeIdentifiers::EncapsulatorData) {
            ++pastedEncapsulators;
        }
    }

    CHECK(pastedGroup.size() == memberIds.size() + 1);
    CHECK(pastedEncapsulators == 1);
}

TEST_CASE("a pasted child keeps its own colour instead of taking its parent's", "[graph][clipboard]")
{
    SequenceTreeAudioProcessor processor;

    GraphState& graph = processor.document.graphState;

    Clipboard clipboard(graph, processor.document.undoManager);

    const int rootId  = createRoot(graph, 0, 0);
    const int childId = createChild(graph, rootId, 100, 0);

    const std::vector<int> copiedIds { rootId, childId };

    int pastedChildId = 0;

    graph.setNodeColour(rootId, "ff993300", nullptr);
    graph.setNodeColour(childId, "ff0033cc", nullptr);

    clipboard.copy(copiedIds);

    const std::vector<int> pastedIds = clipboard.pasteAt({ 600, 600 });

    for (const int pastedId : pastedIds) {
        if (graph.getNode(pastedId).getType() == ValueTreeIdentifiers::NodeData) {
            pastedChildId = pastedId;
        }
    }

    REQUIRE(pastedChildId != 0);

    CHECK(graph.getNode(pastedChildId).getProperty(ValueTreeIdentifiers::NodeColour).toString() == "ff0033cc");
}

TEST_CASE("a pasted node keeps a copied parent when its other copied parent is left out, so it is not made a root", "[graph][clipboard]")
{
    SequenceTreeAudioProcessor processor;

    GraphState& graph = processor.document.graphState;

    Clipboard clipboard(graph, processor.document.undoManager);

    const int rootId    = createRoot(graph, 0, 0);
    const int hostId    = createChild(graph, rootId, 100, 0);
    const int sharedId  = createChild(graph, rootId, 300, 0);
    const int optionId  = NodeFactory(graph, nullptr).createNode(hostId, ValueTreeIdentifiers::AlternativeNodeData, NodeInfo::Position { 200, 100, 25 }).getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    const std::vector<int> copiedIds { optionId, rootId, sharedId };

    int pastedRoots    = 0;
    int pastedRootId   = 0;
    int pastedSharedId = 0;

    graph.connectNodes(optionId, sharedId, nullptr);

    clipboard.copy(copiedIds);

    const std::vector<int> pastedIds = clipboard.pasteAt({ 600, 600 });

    for (const int pastedId : pastedIds) {
        const juce::Identifier pastedType = graph.getNode(pastedId).getType();

        if (pastedType == ValueTreeIdentifiers::RootNodeData) {
            ++pastedRoots;
            pastedRootId = pastedId;
        }

        if (pastedType == ValueTreeIdentifiers::NodeData) {
            pastedSharedId = pastedId;
        }
    }

    REQUIRE(pastedSharedId != 0);

    CHECK(pastedRoots == 1);
    CHECK(graph.getConnection(pastedRootId, pastedSharedId).isValid());
}

TEST_CASE("a copied cycle of alternatives with no parent that could be a root is left out of the paste", "[graph][clipboard]")
{
    SequenceTreeAudioProcessor processor;

    GraphState& graph = processor.document.graphState;

    Clipboard clipboard(graph, processor.document.undoManager);

    const int rootId   = createRoot(graph, 0, 0);
    const int hostId   = createChild(graph, rootId, 100, 0);
    const int firstId  = NodeFactory(graph, nullptr).createNode(hostId, ValueTreeIdentifiers::AlternativeNodeData, NodeInfo::Position { 200, 100, 25 }).getProperty(ArsNovaUI::CanvasIdentifiers::Id);
    const int secondId = NodeFactory(graph, nullptr).createNode(firstId, ValueTreeIdentifiers::AlternativeNodeData, NodeInfo::Position { 300, 100, 25 }).getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    const std::vector<int> copiedIds { firstId, secondId };

    graph.connectNodes(secondId, firstId, nullptr);

    clipboard.copy(copiedIds);

    const std::vector<int> pastedIds = clipboard.pasteAt({ 600, 600 });

    CHECK(pastedIds.empty());
}
