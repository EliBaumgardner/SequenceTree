import "JuceKit/JuceProcessor.h";
import "JuceKit/Catch2.h";
import JuceKit.Core;
import SequenceTree.Core;
import SequenceTree.Processor;
import SequenceTree.ProcessorTestSupport;
import std;

TEST_CASE("recolouring a node colours its descendants, is inherited by new children, and undoes as one step", "[graph][colour]")
{
    SequenceTreeAudioProcessor processor;

    GraphState& graph = processor.document.graphState;

    juce::UndoManager undoManager;

    const int rootId       = createRoot(graph, 0, 0);
    const int recolouredId = createChild(graph, rootId, 100, 0);
    const int descendantId = createChild(graph, recolouredId, 200, 0);
    const int siblingId    = createChild(graph, rootId, 100, 100);

    undoManager.beginNewTransaction();

    graph.setNodeColour(recolouredId, "ff336699", JuceKit::Edit::join(undoManager));

    CHECK(graph.nodeIndex.find(recolouredId).getProperty(ValueTreeIdentifiers::NodeColour).toString() == "ff336699");
    CHECK(graph.nodeIndex.find(descendantId).getProperty(ValueTreeIdentifiers::NodeColour).toString() == "ff336699");

    CHECK_FALSE(graph.nodeIndex.find(rootId).hasProperty(ValueTreeIdentifiers::NodeColour));
    CHECK_FALSE(graph.nodeIndex.find(siblingId).hasProperty(ValueTreeIdentifiers::NodeColour));

    const int newChildId = createChild(graph, descendantId, 300, 0);

    CHECK(graph.nodeIndex.find(newChildId).getProperty(ValueTreeIdentifiers::NodeColour).toString() == "ff336699");

    undoManager.undo();

    CHECK_FALSE(graph.nodeIndex.find(recolouredId).hasProperty(ValueTreeIdentifiers::NodeColour));
    CHECK_FALSE(graph.nodeIndex.find(descendantId).hasProperty(ValueTreeIdentifiers::NodeColour));
}

TEST_CASE("node colours and colour presets survive saving and restoring the plugin state", "[graph][colour]")
{
    SequenceTreeAudioProcessor original;
    SequenceTreeAudioProcessor restored;

    juce::MemoryBlock savedState;

    juce::ValueTree preset { JuceKit::InterfaceIdentifiers::ColourPreset };

    juce::TemporaryFile patchFile { StateJson::patchExtension };

    const int rootId = createRoot(original.document.graphState, 0, 0);

    original.document.patchFiles.patch.setProperty(JuceKit::PatchIdentifiers::PatchFile, patchFile.getFile().getFullPathName(), nullptr);
    preset.setProperty(JuceKit::InterfaceIdentifiers::PresetColour, "ff00ff00", nullptr);

    original.document.graphState.setNodeColour(rootId, "ff993300", JuceKit::Edit::untracked);

    original.document.colourPresets.appendChild(preset, nullptr);

    original.getStateInformation(savedState);

    const int savedStateSize = static_cast<int>(savedState.getSize());

    restored.setStateInformation(savedState.getData(), savedStateSize);

    REQUIRE(restored.document.colourPresets.getNumChildren() == 1);

    CHECK(restored.document.graphState.nodeIndex.find(rootId).getProperty(ValueTreeIdentifiers::NodeColour).toString() == "ff993300");
    CHECK(restored.document.colourPresets.getChild(0).getProperty(JuceKit::InterfaceIdentifiers::PresetColour).toString() == "ff00ff00");
}
