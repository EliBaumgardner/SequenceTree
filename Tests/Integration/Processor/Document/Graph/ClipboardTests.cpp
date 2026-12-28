import "JuceKit/JuceProcessor.h";
import "JuceKit/Catch2.h";
import JuceKit.Core;
import SequenceTree.Core;
import SequenceTree.Processor;
import SequenceTree.ProcessorTestSupport;
import std;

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
        if (graph.nodeIndex.find(pastedId).getType() != ValueTreeIdentifiers::RootNodeData) {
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

    graph.setNodePosition(graph.nodeIndex.find(childId), originalMoved, JuceKit::Edit::untracked);
    graph.setNodePosition(graph.nodeIndex.find(pastedChildId), pastedMoved, JuceKit::Edit::untracked);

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

    const juce::ValueTree encapsulator = NodeFactory(graph, JuceKit::Edit::untracked).createEncapsulator(memberIds);

    const int encapsulatorId = encapsulator.getProperty(JuceKit::CanvasIdentifiers::Id);

    const std::vector<int> copiedGroup { encapsulatorId };

    clipboard.copy(copiedMember);

    const std::vector<int> pastedMember = clipboard.pasteAt({ 600, 600 });

    REQUIRE(pastedMember.size() == 1);

    CHECK(graph.nodeIndex.find(pastedMember.front()).getType() != ValueTreeIdentifiers::EncapsulatorData);

    clipboard.copy(copiedGroup);

    const std::vector<int> pastedGroup = clipboard.pasteAt({ 900, 900 });

    int pastedEncapsulators = 0;

    for (const int pastedId : pastedGroup) {
        if (graph.nodeIndex.find(pastedId).getType() == ValueTreeIdentifiers::EncapsulatorData) {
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

    graph.setNodeColour(rootId, "ff993300", JuceKit::Edit::untracked);
    graph.setNodeColour(childId, "ff0033cc", JuceKit::Edit::untracked);

    clipboard.copy(copiedIds);

    const std::vector<int> pastedIds = clipboard.pasteAt({ 600, 600 });

    for (const int pastedId : pastedIds) {
        if (graph.nodeIndex.find(pastedId).getType() == ValueTreeIdentifiers::NodeData) {
            pastedChildId = pastedId;
        }
    }

    REQUIRE(pastedChildId != 0);

    CHECK(graph.nodeIndex.find(pastedChildId).getProperty(ValueTreeIdentifiers::NodeColour).toString() == "ff0033cc");
}

TEST_CASE("a pasted node keeps a copied parent when its other copied parent is left out, so it is not made a root", "[graph][clipboard]")
{
    SequenceTreeAudioProcessor processor;

    GraphState& graph = processor.document.graphState;

    Clipboard clipboard(graph, processor.document.undoManager);

    const int rootId    = createRoot(graph, 0, 0);
    const int hostId    = createChild(graph, rootId, 100, 0);
    const int sharedId  = createChild(graph, rootId, 300, 0);
    const int optionId  = NodeFactory(graph, JuceKit::Edit::untracked).createNode(hostId, ValueTreeIdentifiers::AlternativeNodeData, NodeInfo::Position { 200, 100, 25 }).getProperty(JuceKit::CanvasIdentifiers::Id);

    const std::vector<int> copiedIds { optionId, rootId, sharedId };

    int pastedRoots    = 0;
    int pastedRootId   = 0;
    int pastedSharedId = 0;

    graph.connectNodes(optionId, sharedId, JuceKit::Edit::untracked);

    clipboard.copy(copiedIds);

    const std::vector<int> pastedIds = clipboard.pasteAt({ 600, 600 });

    for (const int pastedId : pastedIds) {
        const juce::Identifier pastedType = graph.nodeIndex.find(pastedId).getType();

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
    const int firstId  = NodeFactory(graph, JuceKit::Edit::untracked).createNode(hostId, ValueTreeIdentifiers::AlternativeNodeData, NodeInfo::Position { 200, 100, 25 }).getProperty(JuceKit::CanvasIdentifiers::Id);
    const int secondId = NodeFactory(graph, JuceKit::Edit::untracked).createNode(firstId, ValueTreeIdentifiers::AlternativeNodeData, NodeInfo::Position { 300, 100, 25 }).getProperty(JuceKit::CanvasIdentifiers::Id);

    const std::vector<int> copiedIds { firstId, secondId };

    graph.connectNodes(secondId, firstId, JuceKit::Edit::untracked);

    clipboard.copy(copiedIds);

    const std::vector<int> pastedIds = clipboard.pasteAt({ 600, 600 });

    CHECK(pastedIds.empty());
}

TEST_CASE("pasting a root into a patch that has no settings for its voice adds them, in the same undo step as the paste", "[graph][clipboard]")
{
    SequenceTreeAudioProcessor processor;
    SequenceTreeAudioProcessor emptyPatch;

    GraphState& graph = processor.document.graphState;

    Clipboard clipboard(graph, processor.document.undoManager);

    constexpr int voiceId = 4;

    const std::vector<TraversalInfo::Key> voices { { voiceId, 0 } };

    const int rootId = createRoot(graph, 0, 0);

    const std::vector<int> copiedIds { rootId };

    juce::MemoryBlock emptyState;

    graph.traversals.equipRoot(graph.nodeIndex.find(rootId), voices, JuceKit::Edit::untracked);

    clipboard.copy(copiedIds);

    emptyPatch.getStateInformation(emptyState);

    const int emptyStateSize = static_cast<int>(emptyState.getSize());

    processor.setStateInformation(emptyState.getData(), emptyStateSize);

    REQUIRE_FALSE(graph.traversals.map.getChildWithProperty(ValueTreeIdentifiers::TraversalId, voiceId).isValid());

    const std::vector<int> pastedIds = clipboard.pasteAt({ 600, 600 });

    const bool settingsAfterPaste = graph.traversals.map.getChildWithProperty(ValueTreeIdentifiers::TraversalId, voiceId).isValid();

    processor.document.undoManager.undo();

    CHECK(pastedIds.size() == 1);
    CHECK(settingsAfterPaste);
    CHECK_FALSE(graph.traversals.map.getChildWithProperty(ValueTreeIdentifiers::TraversalId, voiceId).isValid());
}
