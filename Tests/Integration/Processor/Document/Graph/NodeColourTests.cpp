#include <catch2/catch_test_macros.hpp>

#include "Processor/PluginProcessor.h"
#include "Processor/Document/Graph/GraphState.h"
#include "Processor/Document/Schema/ValueTreeIdentifiers.h"
#include <ArsNovaUI/Theme/InterfaceIdentifiers.h>
#include "Processor/Document/StateJson.h"
#include "Support/GraphBuilders.h"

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

    graph.setNodeColour(recolouredId, "ff336699", &undoManager);

    CHECK(graph.getNode(recolouredId).getProperty(ValueTreeIdentifiers::NodeColour).toString() == "ff336699");
    CHECK(graph.getNode(descendantId).getProperty(ValueTreeIdentifiers::NodeColour).toString() == "ff336699");

    CHECK_FALSE(graph.getNode(rootId).hasProperty(ValueTreeIdentifiers::NodeColour));
    CHECK_FALSE(graph.getNode(siblingId).hasProperty(ValueTreeIdentifiers::NodeColour));

    const int newChildId = createChild(graph, descendantId, 300, 0);

    CHECK(graph.getNode(newChildId).getProperty(ValueTreeIdentifiers::NodeColour).toString() == "ff336699");

    undoManager.undo();

    CHECK_FALSE(graph.getNode(recolouredId).hasProperty(ValueTreeIdentifiers::NodeColour));
    CHECK_FALSE(graph.getNode(descendantId).hasProperty(ValueTreeIdentifiers::NodeColour));
}

TEST_CASE("node colours and colour presets survive saving and restoring the plugin state", "[graph][colour]")
{
    SequenceTreeAudioProcessor original;
    SequenceTreeAudioProcessor restored;

    juce::MemoryBlock savedState;

    juce::ValueTree preset { ArsNovaUI::InterfaceIdentifiers::ColourPreset };

    juce::TemporaryFile patchFile { StateJson::patchExtension };

    const int rootId = createRoot(original.document.graphState, 0, 0);

    original.document.patch.setProperty(ValueTreeIdentifiers::PatchFile, patchFile.getFile().getFullPathName(), nullptr);
    preset.setProperty(ArsNovaUI::InterfaceIdentifiers::PresetColour, "ff00ff00", nullptr);

    original.document.graphState.setNodeColour(rootId, "ff993300", nullptr);

    original.document.colourPresets.appendChild(preset, nullptr);

    original.getStateInformation(savedState);

    const int savedStateSize = static_cast<int>(savedState.getSize());

    restored.setStateInformation(savedState.getData(), savedStateSize);

    REQUIRE(restored.document.colourPresets.getNumChildren() == 1);

    CHECK(restored.document.graphState.getNode(rootId).getProperty(ValueTreeIdentifiers::NodeColour).toString() == "ff993300");
    CHECK(restored.document.colourPresets.getChild(0).getProperty(ArsNovaUI::InterfaceIdentifiers::PresetColour).toString() == "ff00ff00");
}
