#include <catch2/catch_session.hpp>
#include <catch2/catch_test_macros.hpp>

#include "Processor/PluginProcessor.h"
#include "Processor/Document/Graph/Clipboard.h"
#include "Processor/Document/Graph/GraphState.h"
#include "Processor/AudioModel/RTGraphBuilder.h"
#include "Processor/Document/TypedProperties.h"
#include "Processor/Document/ValueTreeIdentifiers.h"
#include <ArsNovaUI/Canvas/CanvasIdentifiers.h>
#include <ArsNovaUI/Theme/InterfaceIdentifiers.h>
#include "Core/Traversal/TraversalLogic.h"
#include "Core/Traversal/TraversalPool.h"
#include "Core/Traversal/TraversalRule.h"
#include "Core/Script/ScriptCompiler.h"
#include "Processor/Document/Graph/NodeFactory.h"
#include "Processor/Document/Graph/ArrowBindingOps.h"
#include "Processor/Document/StateJson.h"
#include "Processor/Document/RecentPatches.h"
#include "Processor/Document/Ornaments/OrnamentLibraries.h"
#include "Processor/Document/Ornaments/OrnamentFigure.h"
#include "Editor/Canvas/GraphDocument.h"

#include <memory>
#include <cstdlib>
#include <string>
#include <vector>

int main(int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI juceInitialiser;

    return Catch::Session().run(argc, argv);
}

static const GraphSnapshot::NodeMap& rebuildAndPublish(SequenceTreeAudioProcessor& processor)
{
    processor.rtGraphBuilder.rebuildAllGraphs();

    const Snapshot* snapshot = processor.snapshots.getPublished();

    REQUIRE(snapshot != nullptr);
    REQUIRE(snapshot->globalNodes != nullptr);

    return *snapshot->globalNodes;
}

static int createRoot(GraphState& graph, int x, int y)
{
    NodeFactory(graph, nullptr).createRootNode(NodeInfo::Position { x, y, 25 });

    const juce::ValueTree root = graph.nodeMap.getChild(graph.nodeMap.getNumChildren() - 1);

    REQUIRE(root.getType() == ValueTreeIdentifiers::RootNodeData);

    return root.getProperty(ArsNovaUI::CanvasIdentifiers::Id);
}

static int createChild(GraphState& graph, int parentId, int x, int y)
{
    const juce::ValueTree child = NodeFactory(graph, nullptr).createNode(parentId, ValueTreeIdentifiers::NodeData, NodeInfo::Position { x, y, 25 });

    return child.getProperty(ArsNovaUI::CanvasIdentifiers::Id);
}

TEST_CASE("arrow length sets the connection duration, and moving a node retimes it", "[graph]")
{
    SequenceTreeAudioProcessor processor;
    GraphState& graph = processor.document.graphState;

    const int rootId  = createRoot(graph, 0, 0);
    const int childId = createChild(graph, rootId, 100, 0);

    const GraphSnapshot::NodeMap& built = rebuildAndPublish(processor);

    REQUIRE(built.find(rootId)->findConnection(childId) != nullptr);
    CHECK(built.find(rootId)->findConnection(childId)->duration == 500);

    graph.setNodePosition(graph.getNode(childId), NodeInfo::Position { 200, 0, 25 }, nullptr);
    const std::vector<int> movedIds { childId };
    processor.rtGraphBuilder.updateDurationMaps(movedIds);

    const GraphSnapshot::NodeMap& moved = *processor.snapshots.getPublished()->globalNodes;

    CHECK(moved.find(rootId)->findConnection(childId)->duration == 1000);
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
    REQUIRE(built.find(sharedChildId) != nullptr);
    CHECK(built.find(sharedChildId)->parentId == firstParentId);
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
    alternativeArrow.yMultiplier = 1.0;

    ArrowBindingOps::setArrowInfo(graph.getConnection(hostId, alternativeId), alternativeArrow, nullptr);

    const int builtDuration = rebuildAndPublish(processor).find(alternativeId)->alternativeArrowDuration;

    graph.setNodePosition(graph.getNode(hostId), NodeInfo::Position { 100, -150, 25 }, nullptr);

    processor.rtGraphBuilder.updateDurationMaps(movedIds);

    const int movedDuration = processor.snapshots.getPublished()->globalNodes->find(alternativeId)->alternativeArrowDuration;

    const int rebuiltDuration = rebuildAndPublish(processor).find(alternativeId)->alternativeArrowDuration;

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

    graph.connectNodes(secondParentId, sharedChildId, nullptr);

    const GraphSnapshot::NodeMap& built = rebuildAndPublish(processor);

    REQUIRE(built.find(secondParentId)->findConnection(sharedChildId) != nullptr);
    CHECK(built.find(firstParentId) ->findConnection(sharedChildId)->duration == 500);
    CHECK(built.find(secondParentId)->findConnection(sharedChildId)->duration == 500);

    graph.setNodePosition(graph.getNode(sharedChildId), NodeInfo::Position { 300, 0, 25 }, nullptr);
    const std::vector<int> movedIds { sharedChildId };
    processor.rtGraphBuilder.updateDurationMaps(movedIds);

    const GraphSnapshot::NodeMap& moved = *processor.snapshots.getPublished()->globalNodes;

    CHECK(moved.find(firstParentId) ->findConnection(sharedChildId)->duration == 1000);
    CHECK(moved.find(secondParentId)->findConnection(sharedChildId)->duration == 1000);
}

TEST_CASE("a child directly below its parent is a chord link and is never stepped into", "[graph]")
{
    SequenceTreeAudioProcessor processor;
    GraphState& graph = processor.document.graphState;

    const int rootId  = createRoot(graph, 0, 0);
    const int chordId = createChild(graph, rootId, 0, 100);

    const GraphSnapshot::NodeMap& nodes = rebuildAndPublish(processor);

    CHECK(nodes.find(rootId)->findConnection(chordId)->duration == 0);

    NodeRowSlab    rows(NodeRowSlab::previewRowCapacity);
    TraversalLogic logic;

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

    CHECK(nodes.find(childId)->countLimit       == 3);
    CHECK(nodes.find(childId)->switchCountLimit == 2);
}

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
    juce::MemoryBlock          savedState;
    juce::ValueTree            preset { ArsNovaUI::InterfaceIdentifiers::ColourPreset };
    juce::TemporaryFile        patchFile { StateJson::patchExtension };

    const int rootId = createRoot(original.document.graphState, 0, 0);

    original.document.patch.setProperty(ValueTreeIdentifiers::PatchFile, patchFile.getFile().getFullPathName(), nullptr);

    original.document.graphState.setNodeColour(rootId, "ff993300", nullptr);

    preset.setProperty(ArsNovaUI::InterfaceIdentifiers::PresetColour, "ff00ff00", nullptr);

    original.document.colourPresets.appendChild(preset, nullptr);

    original.getStateInformation(savedState);

    const int savedStateSize = static_cast<int>(savedState.getSize());

    restored.setStateInformation(savedState.getData(), savedStateSize);

    CHECK(restored.document.graphState.getNode(rootId).getProperty(ValueTreeIdentifiers::NodeColour).toString() == "ff993300");
    REQUIRE(restored.document.colourPresets.getNumChildren() == 1);
    CHECK(restored.document.colourPresets.getChild(0).getProperty(ArsNovaUI::InterfaceIdentifiers::PresetColour).toString() == "ff00ff00");
}

TEST_CASE("saving the open patch writes an empty patch to its file and lists it in the recent patches", "[graph][patch]")
{
    SequenceTreeAudioProcessor processor;
    juce::MemoryBlock          savedState;
    juce::TemporaryFile        patchFile { StateJson::patchExtension };
    juce::TemporaryFile        listFile  { ".txt" };

    const juce::Array<juce::File> listedFiles { patchFile.getFile() };

    processor.document.patch.setProperty(ValueTreeIdentifiers::PatchFile, patchFile.getFile().getFullPathName(), nullptr);

    processor.document.recentPatches.listFile = listFile.getFile();

    processor.getStateInformation(savedState);

    CHECK(! patchFile.getFile().existsAsFile());

    REQUIRE(processor.savePatchFile());

    CHECK(patchFile.getFile().existsAsFile());
    CHECK(processor.document.recentPatches.files() == listedFiles);
}

TEST_CASE("the plugin state never writes the patch file, only saving the open patch does", "[graph][patch]")
{
    SequenceTreeAudioProcessor processor;
    juce::MemoryBlock          savedState;
    juce::TemporaryFile        patchFile { StateJson::patchExtension };
    juce::TemporaryFile        listFile  { ".txt" };

    processor.document.patch.setProperty(ValueTreeIdentifiers::PatchFile, patchFile.getFile().getFullPathName(), nullptr);

    processor.document.recentPatches.listFile = listFile.getFile();

    createRoot(processor.document.graphState, 0, 0);

    processor.getStateInformation(savedState);

    CHECK(! patchFile.getFile().existsAsFile());

    CHECK(processor.savePatchFile());

    CHECK(patchFile.getFile().existsAsFile());
}

TEST_CASE("the open patch has unsaved changes after an edit until it is saved or a state is restored", "[graph][patch]")
{
    SequenceTreeAudioProcessor processor;
    juce::MemoryBlock          savedState;
    juce::TemporaryFile        patchFile { StateJson::patchExtension };
    juce::TemporaryFile        listFile  { ".txt" };

    processor.document.patch.setProperty(ValueTreeIdentifiers::PatchFile, patchFile.getFile().getFullPathName(), nullptr);

    processor.document.recentPatches.listFile = listFile.getFile();

    CHECK_FALSE(processor.document.unsavedChanges.hasChanges.load());

    createRoot(processor.document.graphState, 0, 0);

    CHECK(processor.document.unsavedChanges.hasChanges.load());

    REQUIRE(processor.savePatchFile());

    CHECK_FALSE(processor.document.unsavedChanges.hasChanges.load());

    createRoot(processor.document.graphState, 100, 100);

    processor.getStateInformation(savedState);

    CHECK(processor.document.unsavedChanges.hasChanges.load());

    const int savedSize = static_cast<int>(savedState.getSize());

    processor.setStateInformation(savedState.getData(), savedSize);

    CHECK_FALSE(processor.document.unsavedChanges.hasChanges.load());
}

TEST_CASE("the grid multipliers survive saving and restoring the plugin state", "[graph][canvas]")
{
    SequenceTreeAudioProcessor original;
    SequenceTreeAudioProcessor restored;
    juce::MemoryBlock          savedState;
    juce::TemporaryFile        patchFile { StateJson::patchExtension };

    original.document.patch.setProperty(ValueTreeIdentifiers::PatchFile, patchFile.getFile().getFullPathName(), nullptr);

    original.document.canvasSettings.setProperty(ValueTreeIdentifiers::GraphGridMultiplier, 3.5, nullptr);
    original.document.canvasSettings.setProperty(ValueTreeIdentifiers::OrnamentGridMultiplier, 1.5, nullptr);

    original.getStateInformation(savedState);

    const int savedStateSize = static_cast<int>(savedState.getSize());

    restored.setStateInformation(savedState.getData(), savedStateSize);

    CHECK(static_cast<double>(restored.document.canvasSettings.getProperty(ValueTreeIdentifiers::GraphGridMultiplier)) == 3.5);
    CHECK(static_cast<double>(restored.document.canvasSettings.getProperty(ValueTreeIdentifiers::OrnamentGridMultiplier)) == 1.5);
}

TEST_CASE("recent patches list the recorded patch files newest first, without missing files, up to the limit", "[graph][patch]")
{
    const juce::File temporaryFolder = juce::File::getSpecialLocation(juce::File::tempDirectory);
    const juce::File folder          = temporaryFolder.getNonexistentChildFile("RecentPatches", "", false);

    RecentPatches recentPatches;

    juce::Array<juce::File> patchFiles;

    folder.createDirectory();

    recentPatches.listFile = folder.getChildFile("Recent Patches.txt");

    for (int index = 0; index <= RecentPatches::maximumPatchCount; ++index) {
        const juce::String patchName = "Patch " + juce::String(index);

        const juce::File patchFile = folder.getChildFile(patchName).withFileExtension(StateJson::patchExtension);

        patchFile.create();

        patchFiles.add(patchFile);

        recentPatches.record(patchFile);
    }

    const juce::Array<juce::File> newestFirst { patchFiles[6], patchFiles[5], patchFiles[4], patchFiles[3], patchFiles[2], patchFiles[1] };

    CHECK(recentPatches.files() == newestFirst);

    recentPatches.record(patchFiles[3]);

    const juce::Array<juce::File> reopenedFirst { patchFiles[3], patchFiles[6], patchFiles[5], patchFiles[4], patchFiles[2], patchFiles[1] };

    CHECK(recentPatches.files() == reopenedFirst);

    patchFiles[5].deleteFile();

    const juce::Array<juce::File> withoutDeleted { patchFiles[3], patchFiles[6], patchFiles[4], patchFiles[2], patchFiles[1] };

    CHECK(recentPatches.files() == withoutDeleted);

    folder.deleteRecursively();
}

struct LegacyStateWriter : SequenceTreeAudioProcessor
{
    static void write(const juce::XmlElement& element, juce::MemoryBlock& destination)
    {
        copyXmlToBinary(element, destination);
    }
};

TEST_CASE("the plugin state is saved as JSON text", "[graph]")
{
    SequenceTreeAudioProcessor original;
    juce::MemoryBlock          savedState;
    juce::TemporaryFile        patchFile { StateJson::patchExtension };

    original.document.patch.setProperty(ValueTreeIdentifiers::PatchFile, patchFile.getFile().getFullPathName(), nullptr);

    original.document.canvasSettings.setProperty(ValueTreeIdentifiers::GraphGridMultiplier, 3.5, nullptr);

    original.getStateInformation(savedState);

    const juce::String savedText = savedState.toString();

    juce::var parsed;

    REQUIRE(juce::JSON::parse(savedText, parsed).wasOk());
    CHECK(parsed.getProperty("type", juce::var()).toString() == ValueTreeIdentifiers::PluginState.toString());
    CHECK(parsed.getProperty("children", juce::var()).size() > 0);
}

TEST_CASE("a state saved in the old binary format still restores", "[graph]")
{
    SequenceTreeAudioProcessor original;
    SequenceTreeAudioProcessor restored;
    juce::MemoryBlock          jsonState;
    juce::MemoryBlock          binaryState;
    juce::TemporaryFile        patchFile { StateJson::patchExtension };

    original.document.patch.setProperty(ValueTreeIdentifiers::PatchFile, patchFile.getFile().getFullPathName(), nullptr);

    original.document.canvasSettings.setProperty(ValueTreeIdentifiers::GraphGridMultiplier, 3.5, nullptr);
    original.document.canvasSettings.setProperty(ValueTreeIdentifiers::OrnamentGridMultiplier, 1.5, nullptr);

    original.getStateInformation(jsonState);

    const int jsonStateSize = static_cast<int>(jsonState.getSize());

    const std::unique_ptr<juce::XmlElement> element = StateJson::read(jsonState.getData(), jsonStateSize);

    REQUIRE(element != nullptr);

    LegacyStateWriter::write(*element, binaryState);

    const int binaryStateSize = static_cast<int>(binaryState.getSize());

    restored.setStateInformation(binaryState.getData(), binaryStateSize);

    CHECK(static_cast<double>(restored.document.canvasSettings.getProperty(ValueTreeIdentifiers::GraphGridMultiplier)) == 3.5);
    CHECK(static_cast<double>(restored.document.canvasSettings.getProperty(ValueTreeIdentifiers::OrnamentGridMultiplier)) == 1.5);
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

TEST_CASE("making another rule live publishes its script with no rules window open", "[graph][rules]")
{
    SequenceTreeAudioProcessor processor;

    const std::string sourceWithGlobal = std::string(defaultTraversalScriptSource()) + "\nint marker = 3;\n";

    const int ruleId = processor.document.traversalRuleState.addRule(0, nullptr).getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    processor.document.traversalRuleState.setRuleSource(ruleId, sourceWithGlobal, nullptr);

    REQUIRE(processor.snapshots.getPublished()->traversalScript != nullptr);

    const std::uint64_t generationBefore = processor.snapshots.getPublished()->traversalScript->generation;

    processor.document.traversalRuleState.activeRuleId.setValue(ruleId, nullptr);

    const RTScript* const published = processor.snapshots.getPublished()->traversalScript.get();

    REQUIRE(published != nullptr);

    CHECK(published->generation != generationBefore);
    CHECK(published->globalDefaults.size() == 1);
}

TEST_CASE("typing in the live rule publishes its script once the typing pauses", "[graph][rules]")
{
    SequenceTreeAudioProcessor processor;

    TraversalRuleState& ruleState = processor.document.traversalRuleState;

    const std::string sourceWithGlobal = std::string(defaultTraversalScriptSource()) + "\nint marker = 3;\n";

    const int liveRuleId       = ruleState.activeRuleId;
    const int pollIntervalMs   = 50;
    const int publishTimeoutMs = 5000;

    const std::uint64_t generationBefore = processor.snapshots.getPublished()->traversalScript->generation;

    ruleState.setRuleSource(liveRuleId, sourceWithGlobal, nullptr);

    CHECK(processor.snapshots.getPublished()->traversalScript->generation == generationBefore);

    const juce::uint32 publishDeadlineMs = juce::Time::getMillisecondCounter() + publishTimeoutMs;

    while (processor.snapshots.getPublished()->traversalScript->generation == generationBefore && juce::Time::getMillisecondCounter() < publishDeadlineMs) {
        juce::Thread::sleep(pollIntervalMs);

        juce::Timer::callPendingTimersSynchronously();
    }

    const RTScript* const published = processor.snapshots.getPublished()->traversalScript.get();

    REQUIRE(published != nullptr);

    CHECK(published->generation != generationBefore);
    CHECK(published->globalDefaults.size() == 1);
}

TEST_CASE("typing in a rule that is not live publishes nothing", "[graph][rules]")
{
    SequenceTreeAudioProcessor processor;

    TraversalRuleState& ruleState = processor.document.traversalRuleState;

    const std::string sourceWithGlobal = std::string(defaultTraversalScriptSource()) + "\nint marker = 3;\n";

    const int otherRuleId = ruleState.addRule(0, nullptr).getProperty(ArsNovaUI::CanvasIdentifiers::Id);
    const int pauseWaitMs = 600;

    const std::uint64_t generationBefore = processor.snapshots.getPublished()->traversalScript->generation;

    ruleState.setRuleSource(otherRuleId, sourceWithGlobal, nullptr);

    juce::Thread::sleep(pauseWaitMs);

    juce::Timer::callPendingTimersSynchronously();

    CHECK(processor.snapshots.getPublished()->traversalScript->generation == generationBefore);
}

TEST_CASE("a rule change that leaves the live rule and its text alone publishes nothing", "[graph][rules]")
{
    SequenceTreeAudioProcessor processor;

    TraversalRuleState& ruleState = processor.document.traversalRuleState;

    const int liveRuleId = ruleState.activeRuleId;

    const std::uint64_t generationBefore = processor.snapshots.getPublished()->traversalScript->generation;

    ruleState.setRuleName(liveRuleId, "renamed", nullptr);

    CHECK(processor.snapshots.getPublished()->traversalScript->generation == generationBefore);

    const int otherRuleId = ruleState.addRule(0, nullptr).getProperty(ArsNovaUI::CanvasIdentifiers::Id);
    const int folderId    = ruleState.addFolder(0, nullptr).getProperty(ValueTreeIdentifiers::FolderId);

    CHECK(processor.snapshots.getPublished()->traversalScript->generation == generationBefore);

    ruleState.moveRule(otherRuleId, folderId, -1, nullptr);
    ruleState.moveRule(otherRuleId, 0, liveRuleId, nullptr);

    CHECK(processor.snapshots.getPublished()->traversalScript->generation == generationBefore);

    ruleState.removeRule(otherRuleId, nullptr);
    ruleState.removeFolder(folderId, nullptr);

    CHECK(processor.snapshots.getPublished()->traversalScript->generation == generationBefore);
}

TEST_CASE("processBlock leaves a restore that is still pending for the message thread", "[graph][state]")
{
    constexpr double sampleRate = 48000.0;
    constexpr int    blockSize  = 512;

    SequenceTreeAudioProcessor processor;

    juce::AudioBuffer<float> buffer(2, blockSize);

    juce::MidiBuffer midi;

    createRoot(processor.document.graphState, 0, 0);

    processor.pendingRestoreState = juce::ValueTree(ValueTreeIdentifiers::NodeMap);

    processor.prepareToPlay(sampleRate, blockSize);
    processor.processBlock(buffer, midi);
    processor.releaseResources();

    CHECK(processor.pendingRestoreState.isValid());
    CHECK(processor.document.graphState.nodeMap.getNumChildren() == 1);
}

TEST_CASE("a session saved before the schema version existed still restores and is saved with the current version", "[graph][state]")
{
    SequenceTreeAudioProcessor processor;
    juce::MemoryBlock          resavedState;

    const juce::File fixture = juce::File(__FILE__).getParentDirectory().getParentDirectory().getChildFile("Fixtures/savedBeforeSchemaVersion.sqtree");

    REQUIRE(fixture.existsAsFile());

    juce::MemoryBlock fixtureBytes;

    REQUIRE(fixture.loadFileAsData(fixtureBytes));

    const int fixtureSize = static_cast<int>(fixtureBytes.getSize());

    processor.setStateInformation(fixtureBytes.getData(), fixtureSize);

    REQUIRE(processor.document.graphState.nodeMap.getNumChildren() == 1);

    CHECK(processor.document.graphState.getNode(1).getProperty(ValueTreeIdentifiers::NodeColour).toString() == "ff993300");
    CHECK(static_cast<double>(processor.document.canvasSettings.getProperty(ValueTreeIdentifiers::GraphGridMultiplier)) == 3.5);

    processor.getStateInformation(resavedState);

    const std::unique_ptr<juce::XmlElement> resaved = StateJson::read(resavedState.getData(), static_cast<int>(resavedState.getSize()));

    REQUIRE(resaved != nullptr);

    CHECK(resaved->getIntAttribute(ValueTreeIdentifiers::SchemaVersion.toString()) == PluginDocument::schemaVersion);
}

TEST_CASE("a session saved by a newer schema version is not loaded", "[graph][state]")
{
    SequenceTreeAudioProcessor processor;

    const juce::String newerState = "{\"type\":\"PluginState\",\"properties\":{\"SchemaVersion\":\"" + juce::String(PluginDocument::schemaVersion + 1)
                                    + "\"},\"children\":[{\"type\":\"NodeMap\",\"properties\":{},\"children\":[{\"type\":\"RootNodeData\",\"properties\":{\"Id\":\"1\"},\"children\":[]}]}]}";

    const int newerStateSize = static_cast<int>(newerState.getNumBytesAsUTF8());

    processor.setStateInformation(newerState.toRawUTF8(), newerStateSize);

    CHECK(processor.document.graphState.nodeMap.getNumChildren() == 0);
}

static std::unique_ptr<juce::XmlElement> readStateText(const juce::String& text)
{
    return StateJson::read(text.toRawUTF8(), static_cast<int>(text.getNumBytesAsUTF8()));
}

static juce::String nodeMapState(const juce::String& nodes)
{
    return "{\"type\":\"PluginState\",\"properties\":{},\"children\":[{\"type\":\"NodeMap\",\"properties\":{},\"children\":[" + nodes + "]}]}";
}

TEST_CASE("a state nested far past any real document is not read, and a shallow one is", "[graph][state]")
{
    constexpr int deepLevels    = 300;
    constexpr int shallowLevels = 10;

    const juce::String opening = "{\"type\":\"Level\",\"properties\":{},\"children\":[";
    const juce::String closing = "]}";

    const juce::String deepState    = juce::String::repeatedString(opening, deepLevels) + juce::String::repeatedString(closing, deepLevels);
    const juce::String shallowState = juce::String::repeatedString(opening, shallowLevels) + juce::String::repeatedString(closing, shallowLevels);

    CHECK(readStateText(deepState) == nullptr);
    CHECK(readStateText(shallowState) != nullptr);
}

TEST_CASE("brackets, escaped quotes and non-ASCII text inside a value are not counted as nesting", "[graph][state]")
{
    constexpr int bracketCount = 500;

    const juce::String brackets = juce::String::repeatedString("[", bracketCount);
    const juce::String accent   = juce::String::fromUTF8("\xc3\xa9");

    const juce::String state = "{\"type\":\"Root\",\"properties\":{\"Label\":\"" + brackets + "\\\" \\\\ " + accent + " " + brackets + "\"},\"children\":[]}";

    const std::unique_ptr<juce::XmlElement> element = readStateText(state);

    REQUIRE(element != nullptr);

    CHECK(element->getStringAttribute("Label").contains(accent));
}

TEST_CASE("a state whose properties or children are not an object and an array is not read", "[graph][state]")
{
    CHECK(readStateText("{\"type\":\"Root\",\"properties\":\"text\",\"children\":[]}") == nullptr);
    CHECK(readStateText("{\"type\":\"Root\",\"properties\":{},\"children\":\"text\"}") == nullptr);
    CHECK(readStateText("{\"type\":\"Root\",\"properties\":{},\"children\":[]}") != nullptr);
}

TEST_CASE("a state with two nodes sharing an id is not loaded", "[graph][state]")
{
    SequenceTreeAudioProcessor processor;

    const juce::String duplicated = nodeMapState("{\"type\":\"RootNodeData\",\"properties\":{\"Id\":\"1\"},\"children\":[]},{\"type\":\"NodeData\",\"properties\":{\"Id\":\"1\"},\"children\":[]}");

    const int duplicatedSize = static_cast<int>(duplicated.getNumBytesAsUTF8());

    processor.setStateInformation(duplicated.toRawUTF8(), duplicatedSize);

    CHECK(processor.document.graphState.nodeMap.getNumChildren() == 0);
}

TEST_CASE("a state with a node type that does not exist is not loaded", "[graph][state]")
{
    SequenceTreeAudioProcessor processor;

    const juce::String unknown = nodeMapState("{\"type\":\"RootNodeData\",\"properties\":{\"Id\":\"1\"},\"children\":[]},{\"type\":\"NotANode\",\"properties\":{\"Id\":\"2\"},\"children\":[]}");

    const int unknownSize = static_cast<int>(unknown.getNumBytesAsUTF8());

    processor.setStateInformation(unknown.toRawUTF8(), unknownSize);

    CHECK(processor.document.graphState.nodeMap.getNumChildren() == 0);
}

TEST_CASE("a refused state leaves its reason in loadError and a later good state clears it", "[graph][state]")
{
    SequenceTreeAudioProcessor processor;

    const juce::String duplicated = nodeMapState("{\"type\":\"RootNodeData\",\"properties\":{\"Id\":\"1\"},\"children\":[]},{\"type\":\"NodeData\",\"properties\":{\"Id\":\"1\"},\"children\":[]}");
    const juce::String good       = nodeMapState("{\"type\":\"RootNodeData\",\"properties\":{\"Id\":\"1\"},\"children\":[]}");
    const juce::String notAState  = "not a state";

    const int duplicatedSize = static_cast<int>(duplicated.getNumBytesAsUTF8());
    const int goodSize       = static_cast<int>(good.getNumBytesAsUTF8());
    const int notAStateSize  = static_cast<int>(notAState.getNumBytesAsUTF8());

    processor.setStateInformation(duplicated.toRawUTF8(), duplicatedSize);

    CHECK(processor.loadError.contains("share the id 1"));

    processor.setStateInformation(notAState.toRawUTF8(), notAStateSize);

    CHECK(processor.loadError.contains("could not be read"));

    processor.setStateInformation(good.toRawUTF8(), goodSize);

    CHECK(processor.loadError.isEmpty());
    CHECK(processor.document.graphState.nodeMap.getNumChildren() == 1);
}

TEST_CASE("a state with a node id that is missing, below 1 or the largest int is refused with the reason in loadError", "[graph][state]")
{
    struct BadId
    {
        const char* property;
        const char* reason;
    };

    SequenceTreeAudioProcessor processor;

    const BadId badIds[] = {
        { "\"Id\":\"0\"",          "has the id 0" },
        { "\"Id\":\"-5\"",         "has the id -5" },
        { "\"Id\":\"2147483647\"", "has the id 2147483647" },
        { "",                      "has the id 0" }
    };

    for (const BadId& badId : badIds) {
        CAPTURE(badId.property);

        const juce::String state     = nodeMapState("{\"type\":\"RootNodeData\",\"properties\":{" + juce::String(badId.property) + "},\"children\":[]}");
        const int          stateSize = static_cast<int>(state.getNumBytesAsUTF8());

        processor.setStateInformation(state.toRawUTF8(), stateSize);

        CHECK(processor.loadError.contains(badId.reason));
        CHECK(processor.document.graphState.nodeMap.getNumChildren() == 0);
    }
}

TEST_CASE("a file that is not a SequenceTree patch is refused and leaves the open patch as it was", "[graph][state]")
{
    SequenceTreeAudioProcessor processor;

    const juce::String otherDocument  = "{\"type\":\"Settings\",\"properties\":{\"Theme\":\"dark\"},\"children\":[]}";
    const juce::String withoutNodeMap = "{\"type\":\"PluginState\",\"properties\":{},\"children\":[{\"type\":\"CanvasSettings\",\"properties\":{},\"children\":[]}]}";

    const int rootId             = createRoot(processor.document.graphState, 0, 0);
    const int otherDocumentSize  = static_cast<int>(otherDocument.getNumBytesAsUTF8());
    const int withoutNodeMapSize = static_cast<int>(withoutNodeMap.getNumBytesAsUTF8());

    processor.setStateInformation(otherDocument.toRawUTF8(), otherDocumentSize);

    CHECK(processor.loadError.contains("not a SequenceTree patch"));
    CHECK(processor.document.graphState.nodeMap.getNumChildren() == 1);

    processor.setStateInformation(withoutNodeMap.toRawUTF8(), withoutNodeMapSize);

    CHECK(processor.loadError.contains("not a SequenceTree patch"));
    CHECK(processor.document.graphState.nodeMap.getNumChildren() == 1);
    CHECK(processor.document.graphState.getNode(rootId).isValid());
}

TEST_CASE("a saved patch cut off partway is refused and leaves the open patch as it was", "[graph][state]")
{
    SequenceTreeAudioProcessor original;
    SequenceTreeAudioProcessor processor;
    juce::MemoryBlock          savedState;
    juce::TemporaryFile        patchFile { StateJson::patchExtension };

    const int originalRootId = createRoot(original.document.graphState, 0, 0);
    const int rootId         = createRoot(processor.document.graphState, 0, 0);

    createChild(original.document.graphState, originalRootId, 100, 0);

    original.document.patch.setProperty(ValueTreeIdentifiers::PatchFile, patchFile.getFile().getFullPathName(), nullptr);

    original.getStateInformation(savedState);

    const int cutOffSize = static_cast<int>(savedState.getSize()) / 2;

    processor.setStateInformation(savedState.getData(), cutOffSize);

    CHECK(processor.loadError.isNotEmpty());
    CHECK(processor.document.graphState.nodeMap.getNumChildren() == 1);
    CHECK(processor.document.graphState.getNode(rootId).isValid());
}

TEST_CASE("an arrow type or binding outside its enum reads as the default", "[graph][canvas]")
{
    constexpr int outOfRangeType    = 9;
    constexpr int outOfRangeBinding = -4;

    const ArrowInfo::Settings defaults;

    juce::ValueTree arrow { "Arrow" };

    arrow.setProperty(ValueTreeIdentifiers::ArrowType,     outOfRangeType,    nullptr);
    arrow.setProperty(ValueTreeIdentifiers::ArrowXBinding, outOfRangeBinding, nullptr);
    arrow.setProperty(ValueTreeIdentifiers::ArrowYBinding, outOfRangeBinding, nullptr);

    const ArrowInfo::Settings read = ArrowBindingOps::getArrowInfo(arrow);

    CHECK(read.type == defaults.type);
    CHECK(read.xBinding == defaults.xBinding);
    CHECK(read.yBinding == defaults.yBinding);
}

TEST_CASE("the arrow binding multipliers survive saving and restoring the plugin state", "[graph][canvas]")
{
    SequenceTreeAudioProcessor original;
    SequenceTreeAudioProcessor restored;
    juce::MemoryBlock          savedState;
    juce::TemporaryFile        patchFile { StateJson::patchExtension };

    const int durationBinding = static_cast<int>(ArrowInfo::Binding::DurationBind);
    const int pitchBinding    = static_cast<int>(ArrowInfo::Binding::PitchBind);

    original.document.patch.setProperty(ValueTreeIdentifiers::PatchFile, patchFile.getFile().getFullPathName(), nullptr);

    original.document.canvasSettings.setProperty(ValueTreeIdentifiers::ArrowXMultiplier, 2.5, nullptr);
    original.document.canvasSettings.setProperty(ValueTreeIdentifiers::ArrowYMultiplier, 0.75, nullptr);
    original.document.canvasSettings.setProperty(ValueTreeIdentifiers::ArrowXBinding,    durationBinding, nullptr);
    original.document.canvasSettings.setProperty(ValueTreeIdentifiers::ArrowYBinding,    pitchBinding, nullptr);
    original.document.canvasSettings.setProperty(ValueTreeIdentifiers::ArrowXTarget,     durationBinding, nullptr);
    original.document.canvasSettings.setProperty(ValueTreeIdentifiers::ArrowYTarget,     pitchBinding, nullptr);

    original.getStateInformation(savedState);

    const int savedStateSize = static_cast<int>(savedState.getSize());

    restored.setStateInformation(savedState.getData(), savedStateSize);

    CHECK(static_cast<double>(restored.document.canvasSettings.getProperty(ValueTreeIdentifiers::ArrowXMultiplier)) == 2.5);
    CHECK(static_cast<double>(restored.document.canvasSettings.getProperty(ValueTreeIdentifiers::ArrowYMultiplier)) == 0.75);
    CHECK(static_cast<int>(restored.document.canvasSettings.getProperty(ValueTreeIdentifiers::ArrowXBinding)) == durationBinding);
    CHECK(static_cast<int>(restored.document.canvasSettings.getProperty(ValueTreeIdentifiers::ArrowYBinding)) == pitchBinding);
    CHECK(static_cast<int>(restored.document.canvasSettings.getProperty(ValueTreeIdentifiers::ArrowXTarget)) == durationBinding);
    CHECK(static_cast<int>(restored.document.canvasSettings.getProperty(ValueTreeIdentifiers::ArrowYTarget)) == pitchBinding);
}

TEST_CASE("a new arrow takes the arrow multiplier the canvas settings hold when it is made", "[graph][canvas]")
{
    SequenceTreeAudioProcessor processor;
    GraphDocument              document(processor.document.graphState, processor.document.undoManager, processor.document.canvasSettings);

    const juce::Point<int>   childPosition { 100, 0 };
    const juce::ModifierKeys noModifiers;

    processor.document.canvasSettings.setProperty(ValueTreeIdentifiers::ArrowXMultiplier, 2.5, nullptr);

    const int rootId = createRoot(processor.document.graphState, 0, 0);

    const juce::ValueTree child = document.addChildNode(rootId, childPosition, noModifiers);

    REQUIRE(child.isValid());

    const int             childId  = child.getProperty(ArsNovaUI::CanvasIdentifiers::Id);
    const juce::ValueTree children = processor.document.graphState.getNode(rootId).getChildWithName(ArsNovaUI::CanvasIdentifiers::NodeChildrenIds);
    const juce::ValueTree arrow    = children.getChildWithProperty(ArsNovaUI::CanvasIdentifiers::Id, childId);

    REQUIRE(arrow.isValid());

    CHECK(static_cast<double>(arrow.getProperty(ValueTreeIdentifiers::ArrowXMultiplier)) == 2.5);
}

TEST_CASE("a new arrow takes the bindings the canvas settings hold, even from a parent whose other arrow was made under different bindings", "[graph][canvas]")
{
    SequenceTreeAudioProcessor processor;
    GraphDocument              document(processor.document.graphState, processor.document.undoManager, processor.document.canvasSettings);

    const juce::Point<int>   firstChildPosition  { 100, 0 };
    const juce::Point<int>   secondChildPosition { 200, 0 };
    const juce::ModifierKeys noModifiers;

    const int noBinding       = static_cast<int>(ArrowInfo::Binding::NoBind);
    const int pitchBinding    = static_cast<int>(ArrowInfo::Binding::PitchBind);
    const int durationBinding = static_cast<int>(ArrowInfo::Binding::DurationBind);

    const int rootId = createRoot(processor.document.graphState, 0, 0);

    processor.document.canvasSettings.setProperty(ValueTreeIdentifiers::ArrowXBinding, durationBinding, nullptr);
    processor.document.canvasSettings.setProperty(ValueTreeIdentifiers::ArrowYBinding, noBinding, nullptr);

    const juce::ValueTree firstChild = document.addChildNode(rootId, firstChildPosition, noModifiers);

    processor.document.canvasSettings.setProperty(ValueTreeIdentifiers::ArrowXBinding, noBinding, nullptr);
    processor.document.canvasSettings.setProperty(ValueTreeIdentifiers::ArrowYBinding, pitchBinding, nullptr);

    const juce::ValueTree secondChild = document.addChildNode(rootId, secondChildPosition, noModifiers);

    REQUIRE(firstChild.isValid());
    REQUIRE(secondChild.isValid());

    const int             firstChildId  = firstChild.getProperty(ArsNovaUI::CanvasIdentifiers::Id);
    const int             secondChildId = secondChild.getProperty(ArsNovaUI::CanvasIdentifiers::Id);
    const juce::ValueTree children      = processor.document.graphState.getNode(rootId).getChildWithName(ArsNovaUI::CanvasIdentifiers::NodeChildrenIds);
    const juce::ValueTree firstArrow    = children.getChildWithProperty(ArsNovaUI::CanvasIdentifiers::Id, firstChildId);
    const juce::ValueTree secondArrow   = children.getChildWithProperty(ArsNovaUI::CanvasIdentifiers::Id, secondChildId);

    REQUIRE(firstArrow.isValid());
    REQUIRE(secondArrow.isValid());

    const ArrowInfo::Settings firstSettings  = ArrowBindingOps::getArrowInfo(firstArrow);
    const ArrowInfo::Settings secondSettings = ArrowBindingOps::getArrowInfo(secondArrow);

    CHECK(firstSettings.xBinding  == ArrowInfo::Binding::DurationBind);
    CHECK(firstSettings.yBinding  == ArrowInfo::Binding::NoBind);
    CHECK(secondSettings.xBinding == ArrowInfo::Binding::NoBind);
    CHECK(secondSettings.yBinding == ArrowInfo::Binding::PitchBind);
}

TEST_CASE("a chain built through the graph walks in order and loops", "[graph][traversal]")
{
    SequenceTreeAudioProcessor processor;
    GraphState& graph = processor.document.graphState;

    const int rootId   = createRoot(graph, 0, 0);
    const int middleId = createChild(graph, rootId, 100, 0);
    const int leafId   = createChild(graph, middleId, 200, 0);

    const GraphSnapshot::NodeMap& nodes = rebuildAndPublish(processor);

    NodeRowSlab    rows(NodeRowSlab::previewRowCapacity);
    TraversalLogic logic;

    logic.childSelector.nodeState.bind(rows, 0);
    logic.reset(rootId, TraversalInfo::Settings {});
    logic.begin(nodes, rootId, 0);

    std::vector<int> visited { logic.primary.target };

    for (int step = 0; step < 6; ++step) {
        visited.push_back(logic.handleNodeEvent(nodes).enteredId);
    }

    const std::vector<int> expected { rootId, middleId, leafId, rootId, middleId, leafId, rootId };

    CHECK(visited == expected);
}

TEST_CASE("a modulator chain built through the graph walks like a node chain", "[graph][traversal][parity]")
{
    SequenceTreeAudioProcessor processor;
    GraphState& graph = processor.document.graphState;

    const int rootId   = createRoot(graph, 0, 0);
    const int middleId = createChild(graph, rootId, 100, 0);
    const int leafId   = createChild(graph, middleId, 200, 0);

    const juce::ValueTree modulatorRoot = NodeFactory(graph, nullptr).createModulatorNode(NodeInfo::Kind::ModulatorRoot, rootId, NodeInfo::Position { 0, 200, 25 });
    const int modulatorRootId = modulatorRoot.getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    const juce::ValueTree modulatorMiddle = NodeFactory(graph, nullptr).createModulatorNode(NodeInfo::Kind::Modulator, modulatorRootId, NodeInfo::Position { 100, 200, 25 });
    const int modulatorMiddleId = modulatorMiddle.getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    const juce::ValueTree modulatorLeaf = NodeFactory(graph, nullptr).createModulatorNode(NodeInfo::Kind::Modulator, modulatorMiddleId, NodeInfo::Position { 200, 200, 25 });
    const int modulatorLeafId = modulatorLeaf.getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    const GraphSnapshot::NodeMap& nodes = rebuildAndPublish(processor);

    NodeRowSlab    rows(NodeRowSlab::previewRowCapacity);
    TraversalLogic logic;

    logic.childSelector.nodeState.bind(rows, 0);
    logic.reset(rootId, TraversalInfo::Settings {});
    logic.mod.activate(modulatorRootId, rootId);
    logic.childSelector.advanceAlternative(nodes, logic.mod.walker, Walk::Modulator, modulatorRootId);

    std::vector<int> visited { logic.mod.walker.target };

    for (int step = 0; step < 6; ++step) {
        logic.decideNextModulator(nodes);
        logic.mod.step();
        logic.childSelector.advanceAlternative(nodes, logic.mod.walker, Walk::Modulator, logic.mod.walker.target);

        visited.push_back(logic.mod.walker.target);
    }

    const std::vector<int> expected { modulatorRootId, modulatorMiddleId, modulatorLeafId,
                                      modulatorRootId, modulatorMiddleId, modulatorLeafId, modulatorRootId };

    CHECK(visited == expected);
    CHECK(nodes.find(middleId) != nullptr);
    CHECK(nodes.find(leafId)   != nullptr);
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

TEST_CASE("the published graph starts from its first unlinked root, or its first root when every root is linked", "[graph]")
{
    SequenceTreeAudioProcessor processor;
    GraphState& graph = processor.document.graphState;

    const int firstRootId   = createRoot(graph, 0, 0);
    const int secondRootId  = createRoot(graph, 0, 400);
    const int firstChildId  = createChild(graph, firstRootId, 100, 0);
    const int secondChildId = createChild(graph, secondRootId, 100, 400);

    REQUIRE(firstRootId < secondRootId);

    CHECK(rebuildAndPublish(processor).startRootId == firstRootId);

    graph.connectNodes(firstChildId, secondRootId, nullptr);
    CHECK(rebuildAndPublish(processor).startRootId == firstRootId);

    graph.connectNodes(secondChildId, firstRootId, nullptr);
    CHECK(rebuildAndPublish(processor).startRootId == firstRootId);

    graph.disconnectNodes(firstChildId, secondRootId, nullptr);
    CHECK(rebuildAndPublish(processor).startRootId == secondRootId);
}

TEST_CASE("a cross root arrow keeps each root's nodes in the published graph once, and the arrow still reaches the other root", "[graph]")
{
    SequenceTreeAudioProcessor processor;
    GraphState& graph = processor.document.graphState;

    const int firstRootId   = createRoot(graph, 0, 0);
    const int secondRootId  = createRoot(graph, 0, 400);
    const int firstChildId  = createChild(graph, firstRootId, 100, 0);
    const int secondChildId = createChild(graph, secondRootId, 100, 400);

    auto sameNodeId = [](const GraphSnapshot::Node& left, const GraphSnapshot::Node& right) { return left.nodeID == right.nodeID; };

    graph.connectNodes(firstChildId, secondRootId, nullptr);

    const GraphSnapshot::NodeMap& published = rebuildAndPublish(processor);

    const GraphSnapshot::Connection* const crossRootConnection = published.find(firstChildId)->findConnection(secondRootId);

    CHECK(std::ranges::adjacent_find(published.sortedById, sameNodeId) == published.sortedById.end());
    CHECK(published.find(secondChildId) != nullptr);
    REQUIRE(crossRootConnection != nullptr);
    CHECK(crossRootConnection->isCrossRoot);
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

    CHECK(static_cast<int>(childNote.getProperty(ValueTreeIdentifiers::MidiPitch)) == startPitch + 2);

    childNote.setProperty(ValueTreeIdentifiers::MidiPitch, 70, nullptr);

    graph.setNodePosition(graph.getNode(childId), NodeInfo::Position { 100, 0, 25 }, nullptr);

    CHECK(static_cast<int>(childNote.getProperty(ValueTreeIdentifiers::MidiPitch)) == 68);

    const GraphSnapshot::NodeMap& nodes = rebuildAndPublish(processor);

    REQUIRE_FALSE(nodes.find(childId)->notes.empty());
    CHECK(nodes.find(childId)->notes.front().pitch == 68);
}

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

    REQUIRE(pastedIds.size() == 2);
    REQUIRE(pastedChildId != 0);

    const juce::ValueTree originalNote = graph.getMidiNotes(childId).getChildWithName(ValueTreeIdentifiers::MidiNoteData);
    const juce::ValueTree pastedNote   = graph.getMidiNotes(pastedChildId).getChildWithName(ValueTreeIdentifiers::MidiNoteData);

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

    const int originalShift = originalEndPitch - originalStartPitch;
    const int pastedShift   = pastedEndPitch - pastedStartPitch;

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

    const std::vector<int> memberIds { firstId, secondId, thirdId };

    const juce::ValueTree encapsulator   = NodeFactory(graph, nullptr).createEncapsulator(memberIds);
    const int             encapsulatorId = encapsulator.getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    const std::vector<int> copiedMember { secondId };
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

    CHECK(pastedRoots == 1);
    REQUIRE(pastedSharedId != 0);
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
    GraphState& graph = processor.document.graphState;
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

    CHECK(graph.getNodePosition(childId).xPosition == 100);
    CHECK(static_cast<int>(connection.getProperty(ValueTreeIdentifiers::ArrowDuration)) == 700);
    CHECK(processor.snapshots.getPublished()->globalNodes->find(rootId)->findConnection(childId)->duration == 700);
    REQUIRE(undoManager.canRedo());

    undoManager.redo();
    processor.rtGraphBuilder.handleUpdateNowIfNeeded();

    CHECK(graph.getNodePosition(childId).xPosition == 200);
    CHECK(static_cast<int>(connection.getProperty(ValueTreeIdentifiers::ArrowDuration)) == ArrowInfo::noDurationOverride);
    CHECK(processor.snapshots.getPublished()->globalNodes->find(rootId)->findConnection(childId)->duration == 1000);
}

TEST_CASE("removing an encapsulator removes its members and every link to them", "[graph][encapsulation]")
{
    SequenceTreeAudioProcessor processor;
    GraphState& graph = processor.document.graphState;

    const int rootId  = createRoot(graph, 0, 0);
    const int firstId = createChild(graph, rootId, 100, 0);
    const int lastId  = createChild(graph, firstId, 200, 0);
    const int afterId = createChild(graph, lastId, 300, 0);

    const std::vector<int> memberIds { firstId, lastId };
    const juce::ValueTree encapsulator = NodeFactory(graph, nullptr).createEncapsulator(memberIds);
    const int encapsulatorId = encapsulator.getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    graph.removeNode(encapsulatorId, nullptr);

    CHECK_FALSE(graph.getNode(encapsulatorId).isValid());
    CHECK_FALSE(graph.getNode(firstId).isValid());
    CHECK_FALSE(graph.getNode(lastId).isValid());
    CHECK(graph.getNode(afterId).isValid());

    CHECK_FALSE(graph.getConnection(rootId, firstId).isValid());
    CHECK(graph.parentIdsOf.count(firstId) == 0);
    CHECK(graph.parentIdsOf.count(lastId)  == 0);
    CHECK(graph.parentIdsOf.count(afterId) == 0);

    const GraphSnapshot::NodeMap& nodes = rebuildAndPublish(processor);

    CHECK(nodes.find(firstId) == nullptr);
    CHECK(nodes.find(lastId)  == nullptr);
}

TEST_CASE("dissolving an encapsulator keeps its members and their arrows", "[graph][encapsulation]")
{
    SequenceTreeAudioProcessor processor;
    GraphState& graph = processor.document.graphState;

    const int rootId  = createRoot(graph, 0, 0);
    const int firstId = createChild(graph, rootId, 100, 0);
    const int lastId  = createChild(graph, firstId, 200, 0);

    const std::vector<int> memberIds { firstId, lastId };
    const juce::ValueTree encapsulator = NodeFactory(graph, nullptr).createEncapsulator(memberIds);
    const int encapsulatorId = encapsulator.getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    CHECK(graph.encapsulation.memberIds(encapsulatorId) == std::vector<int> { firstId, lastId });

    graph.encapsulation.dissolve(encapsulatorId, nullptr);

    CHECK_FALSE(graph.getNode(encapsulatorId).isValid());
    REQUIRE(graph.getNode(firstId).isValid());
    REQUIRE(graph.getNode(lastId).isValid());
    CHECK_FALSE(graph.getNode(firstId).hasProperty(ValueTreeIdentifiers::EncapsulatorId));
    CHECK_FALSE(graph.getNode(lastId).hasProperty(ValueTreeIdentifiers::EncapsulatorId));
    CHECK(graph.getConnection(rootId, firstId).isValid());
    CHECK(graph.getConnection(firstId, lastId).isValid());

    const GraphSnapshot::NodeMap& nodes = rebuildAndPublish(processor);

    CHECK(nodes.find(firstId)->encapsulationEntryId == -1);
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

TEST_CASE("a restored graph indexes, numbers and walks like the one it was saved from", "[graph][traversal]")
{
    SequenceTreeAudioProcessor original;
    SequenceTreeAudioProcessor restored;

    const int rootId   = createRoot(original.document.graphState, 0, 0);
    const int everyId  = createChild(original.document.graphState, rootId, 100, 0);
    const int secondId = createChild(original.document.graphState, rootId, 100, 100);

    original.document.graphState.getNode(secondId).setProperty(ValueTreeIdentifiers::CountLimit, 2, nullptr);

    restored.document.graphState.replaceState(original.document.graphState.nodeMap, original.document.graphState.traversals.map);

    CHECK(restored.document.graphState.allocateNodeId() == original.document.graphState.allocateNodeId());
    CHECK(restored.document.graphState.parentIdsOf      == original.document.graphState.parentIdsOf);
    CHECK(restored.document.graphState.getNode(everyId).isValid());

    std::vector<std::vector<int>> walks;

    for (SequenceTreeAudioProcessor* processor : { &original, &restored }) {
        const GraphSnapshot::NodeMap& nodes = rebuildAndPublish(*processor);

        NodeRowSlab    rows(NodeRowSlab::previewRowCapacity);
        TraversalLogic logic;

        logic.childSelector.nodeState.bind(rows, 0);
        logic.reset(rootId, TraversalInfo::Settings {});
        logic.begin(nodes, rootId, 0);

        std::vector<int> visited { logic.primary.target };

        for (int step = 0; step < 8; ++step) {
            visited.push_back(logic.handleNodeEvent(nodes).enteredId);
        }

        walks.push_back(visited);
    }

    const std::vector<int> expected { rootId, everyId, rootId, secondId, rootId, everyId, rootId, secondId, rootId };

    CHECK(walks[0] == expected);
    CHECK(walks[1] == expected);
}

struct HostPlayHead : juce::AudioPlayHead
{
    PositionInfo position;

    [[nodiscard]] juce::Optional<PositionInfo> getPosition() const override
    {
        return position;
    }
};

struct PlayedNote
{
    int pitch    = 0;
    int velocity = 0;
    int sample   = 0;

    bool operator==(const PlayedNote&) const = default;
};

static constexpr int playedBlockSize  = 512;
static constexpr int playedBlockCount = 400;

static std::vector<PlayedNote> playProcessor(SequenceTreeAudioProcessor& processor, int toolFromBlock = 0, int toolUntilBlock = 0)
{
    constexpr double sampleRate = 48000.0;
    constexpr int    blockSize  = playedBlockSize;
    constexpr int    blockCount = playedBlockCount;

    HostPlayHead             playHead;
    juce::AudioBuffer<float> buffer(2, blockSize);
    juce::MidiBuffer         midi;
    std::vector<PlayedNote>  played;
    double                   ppq = 0.0;

    playHead.position.setIsPlaying(true);
    playHead.position.setBpm(120.0);

    processor.setPlayHead(&playHead);
    processor.prepareToPlay(sampleRate, blockSize);

    midi.ensureSize(2048);

    for (int block = 0; block < blockCount; ++block) {
        const bool toolInUse = block >= toolFromBlock && block < toolUntilBlock;

        processor.playback.traversalSession.previewToolActive.store(toolInUse);

        playHead.position.setPpqPosition(ppq);
        processor.processBlock(buffer, midi);

        ppq += blockSize / sampleRate * *playHead.position.getBpm() / 60.0;

        for (const auto event : midi) {
            if (event.getMessage().isNoteOn()) {
                played.push_back({ event.getMessage().getNoteNumber(), event.getMessage().getVelocity(),
                                   block * blockSize + event.samplePosition });
            }
        }
    }

    processor.releaseResources();
    processor.setPlayHead(nullptr);

    return played;
}

static void addPlayedChain(SequenceTreeAudioProcessor& processor)
{
    GraphState& graph = processor.document.graphState;

    const int rootId  = createRoot(graph, 0, 0);
    const int firstId = createChild(graph, rootId, 100, 0);

    createChild(graph, firstId, 220, 0);
    rebuildAndPublish(processor);
}

static std::vector<PlayedNote> playChainWithScript(const char* scriptSource)
{
    SequenceTreeAudioProcessor processor;

    addPlayedChain(processor);

    processor.snapshots.publishScript(nullptr);

    if (scriptSource != nullptr) {
        ScriptCompileResult compiled = compileTraversalScript(scriptSource);

        REQUIRE(compiled.succeeded());

        processor.snapshots.publishScript(std::make_shared<RTScript>(std::move(compiled.script)));
    }

    return playProcessor(processor);
}

static std::vector<PlayedNote> playChainWithPreviewTool(float hostSync, int toolFromBlock, int toolUntilBlock)
{
    SequenceTreeAudioProcessor processor;

    addPlayedChain(processor);

    processor.hostSyncParameter.store(hostSync);
    processor.setNonRealtime(true);

    return playProcessor(processor, toolFromBlock, toolUntilBlock);
}

static std::vector<PlayedNote> notesFrom(const std::vector<PlayedNote>& notes, int firstSample, int endSample, int shiftSamples)
{
    std::vector<PlayedNote> found;

    for (PlayedNote note : notes) {
        if (note.sample < firstSample || note.sample >= endSample) {
            continue;
        }

        note.sample += shiftSamples;

        found.push_back(note);
    }

    return found;
}

static std::string traversalWithMain(const std::string& mainBody)
{
    return "class Traversal : defaultTraversal {\npublic:\n    Node selectedNode;\n    void main() {\n"
           + mainBody + "\n    }\n};\n";
}

static void setNodePitch(GraphState& graph, int nodeId, int pitch)
{
    juce::ValueTree note = graph.getMidiNotes(nodeId).getChildWithName(ValueTreeIdentifiers::MidiNoteData);

    REQUIRE(note.isValid());

    note.setProperty(ValueTreeIdentifiers::MidiPitch, pitch, nullptr);
}

static void addEveryPlaybackMechanic(SequenceTreeAudioProcessor& processor)
{
    constexpr int flagTraversalType = 2;

    GraphState& graph = processor.document.graphState;

    NodeFactory factory(graph, nullptr);

    const int rootId      = createRoot(graph, 0, 0);
    const int hostId      = createChild(graph, rootId, 100, 0);
    const int stepId      = createChild(graph, hostId, 220, 0);
    const int chordId     = createChild(graph, hostId, 100, 80);
    const int otherRootId = createRoot(graph, 0, 600);
    const int otherStepId = createChild(graph, otherRootId, 120, 600);

    const juce::ValueTree alternative   = factory.createNode(hostId, ValueTreeIdentifiers::AlternativeNodeData, NodeInfo::Position { 100, 150, 25 });
    const juce::ValueTree flag          = factory.createTraversalFlagNode(stepId, NodeInfo::Position { 300, 0, 25 });
    const juce::ValueTree modulatorRoot = factory.createModulatorNode(NodeInfo::Kind::ModulatorRoot, rootId, NodeInfo::Position { 0, 200, 25 });

    const int alternativeId   = alternative.getProperty(ArsNovaUI::CanvasIdentifiers::Id);
    const int modulatorRootId = modulatorRoot.getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    factory.createModulatorNode(NodeInfo::Kind::Modulator, modulatorRootId, NodeInfo::Position { 100, 200, 25 });

    factory.createDanglingArrow(graph.getNode(stepId), { 100, 0 }, ArrowInfo::Settings {});

    graph.connectNodes(stepId, otherRootId, nullptr);

    juce::ValueTree(flag).setProperty(ValueTreeIdentifiers::TraversalFlagValue, flagTraversalType, nullptr);

    setNodePitch(graph, hostId, 62);
    setNodePitch(graph, stepId, 64);
    setNodePitch(graph, chordId, 67);
    setNodePitch(graph, alternativeId, 69);
    setNodePitch(graph, otherStepId, 71);

    rebuildAndPublish(processor);
}

TEST_CASE("a graph with a chord, an alternative, a modulator, a flag, a dangling arrow and a cross root tree connection plays the notes it played before the dispatcher was split", "[graph][playback][parity]")
{
    const std::vector<PlayedNote> playedBeforeTheSplit {
        { 60, 60, 0 },      { 62, 60, 12000 },  { 67, 60, 12000 },  { 64, 60, 26400 },  { 60, 60, 38400 },  { 64, 60, 45600 },
        { 69, 60, 50400 },  { 67, 60, 50400 },  { 60, 60, 69600 },  { 64, 60, 74400 },  { 60, 60, 79200 },  { 62, 60, 81600 },
        { 67, 60, 81600 },  { 60, 60, 86400 },  { 64, 60, 96000 },  { 62, 60, 98400 },  { 67, 60, 98400 },  { 60, 60, 108000 },
        { 71, 60, 108000 }, { 64, 60, 112800 }, { 69, 60, 120000 }, { 67, 60, 120000 }, { 60, 60, 124800 }, { 69, 60, 136800 },
        { 67, 60, 136800 }, { 60, 60, 136800 }, { 64, 60, 144000 }, { 60, 60, 156000 }, { 64, 60, 160800 }, { 71, 60, 165600 },
        { 62, 60, 168000 }, { 67, 60, 168000 }, { 60, 60, 172800 }, { 64, 60, 182400 }, { 62, 60, 184800 }, { 67, 60, 184800 },
        { 60, 60, 194400 }, { 60, 60, 194400 }, { 64, 60, 199200 }
    };

    SequenceTreeAudioProcessor processor;

    addEveryPlaybackMechanic(processor);

    processor.snapshots.publishScript(nullptr);

    CHECK(playProcessor(processor) == playedBeforeTheSplit);
}

TEST_CASE("the note preview tool pauses the live walk, and a plugin not synced to the host resumes it where it paused", "[graph][playback][preview]")
{
    constexpr int toolFromBlock  = 100;
    constexpr int toolUntilBlock = 160;
    constexpr int toolFrom       = toolFromBlock * playedBlockSize;
    constexpr int toolUntil      = toolUntilBlock * playedBlockSize;
    constexpr int pause          = toolUntil - toolFrom;
    constexpr int end            = playedBlockCount * playedBlockSize;

    const std::vector<PlayedNote> uninterrupted = playChainWithPreviewTool(0.0f, 0, 0);
    const std::vector<PlayedNote> paused        = playChainWithPreviewTool(0.0f, toolFromBlock, toolUntilBlock);

    const std::vector<PlayedNote> expectedAfter = notesFrom(uninterrupted, toolFrom + 1, end - pause, pause);

    REQUIRE(expectedAfter.size() > 2);
    CHECK(notesFrom(paused, toolFrom, toolUntil, 0).empty());
    CHECK(notesFrom(paused, toolUntil + 1, end, 0) == expectedAfter);
}

TEST_CASE("the note preview tool pauses the live walk, and a plugin synced to the host resumes it at the host's position", "[graph][playback][preview]")
{
    constexpr int toolFromBlock  = 100;
    constexpr int toolUntilBlock = 160;
    constexpr int toolFrom       = toolFromBlock * playedBlockSize;
    constexpr int toolUntil      = toolUntilBlock * playedBlockSize;
    constexpr int end            = playedBlockCount * playedBlockSize;

    const std::vector<PlayedNote> uninterrupted = playChainWithPreviewTool(1.0f, 0, 0);
    const std::vector<PlayedNote> paused        = playChainWithPreviewTool(1.0f, toolFromBlock, toolUntilBlock);

    const std::vector<PlayedNote> expectedAfter = notesFrom(uninterrupted, toolUntil, end, 0);

    REQUIRE(expectedAfter.size() > 2);
    CHECK(notesFrom(paused, toolFrom, toolUntil, 0).empty());
    CHECK(notesFrom(paused, toolUntil, end, 0) == expectedAfter);
}

TEST_CASE("the default script plays exactly what the built-in traversal plays", "[graph][script]")
{
    const std::vector<PlayedNote> builtIn = playChainWithScript(nullptr);

    REQUIRE(builtIn.size() > 4);
    CHECK(playChainWithScript(defaultTraversalScriptSource()) == builtIn);
}

TEST_CASE("main's playNote values reach the MIDI output, and the rhythm is unchanged", "[graph][script]")
{
    const std::vector<PlayedNote> builtIn = playChainWithScript(nullptr);

    const std::string shifted = traversalWithMain(
        "        selectedNode = advance(1);\n"
        "        int velocity = selectedNode.velocity;\n"
        "        velocity += 10;\n"
        "        playNote(selectedNode, selectedNode.pitch - 12, selectedNode.duration, velocity);");

    const std::vector<PlayedNote> played = playChainWithScript(shifted.c_str());

    REQUIRE(played.size() == builtIn.size());

    CHECK(played.front() == builtIn.front());

    for (std::size_t index = 1; index < played.size(); ++index) {
        CAPTURE(index);
        CHECK(played[index].sample   == builtIn[index].sample);
        CHECK(played[index].pitch    == builtIn[index].pitch - 12);
        CHECK(played[index].velocity == juce::jlimit(0, 127, builtIn[index].velocity + 10));
    }
}

TEST_CASE("a saved patch with branches and a live rule loads and plays exactly as the patch it was saved from", "[graph][state][script]")
{
    SequenceTreeAudioProcessor original;
    SequenceTreeAudioProcessor restored;
    juce::MemoryBlock          savedState;
    juce::TemporaryFile        patchFile { StateJson::patchExtension };

    GraphState&         graph     = original.document.graphState;
    TraversalRuleState& ruleState = original.document.traversalRuleState;

    const std::string shifted = traversalWithMain(
        "        selectedNode = advance(1);\n"
        "        playNote(selectedNode, selectedNode.pitch - 12, selectedNode.duration, selectedNode.velocity);");

    const int rootId   = createRoot(graph, 0, 0);
    const int firstId  = createChild(graph, rootId, 100, 0);
    const int secondId = createChild(graph, rootId, 100, 100);
    const int ruleId   = ruleState.addRule(0, nullptr).getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    createChild(graph, firstId, 220, 0);
    createChild(graph, secondId, 220, 100);

    original.document.patch.setProperty(ValueTreeIdentifiers::PatchFile, patchFile.getFile().getFullPathName(), nullptr);

    ruleState.setRuleSource(ruleId, shifted, nullptr);

    ruleState.activeRuleId.setValue(ruleId, nullptr);

    rebuildAndPublish(original);

    original.getStateInformation(savedState);

    const int savedSize = static_cast<int>(savedState.getSize());

    restored.setStateInformation(savedState.getData(), savedSize);

    const std::vector<PlayedNote> originalNotes = playProcessor(original);
    const std::vector<PlayedNote> restoredNotes = playProcessor(restored);

    CHECK(restored.loadError.isEmpty());
    CHECK(restored.document.traversalRuleState.activeRuleId.get() == ruleId);
    REQUIRE(originalNotes.size() > 4);
    CHECK(restoredNotes == originalNotes);
}

TEST_CASE("a main that never plays is silent, and the walk still keeps time", "[graph][script]")
{
    const std::vector<PlayedNote> builtIn = playChainWithScript(nullptr);

    const std::string silentEveryOther = traversalWithMain(
        "        selectedNode = advance(1);\n"
        "        if selectedNode.id % 2 == 0 {\n"
        "            playNote(selectedNode, selectedNode.pitch, selectedNode.duration, selectedNode.velocity);\n"
        "        }");

    const std::vector<PlayedNote> played = playChainWithScript(silentEveryOther.c_str());

    CHECK(playChainWithScript(traversalWithMain("        selectedNode = advance(1);").c_str()).size() == 1);
    CHECK(played.size() < builtIn.size());
    CHECK(played.size() > 1);

    for (const PlayedNote& note : played) {
        CHECK(std::ranges::find(builtIn, note) != builtIn.end());
    }
}

struct TemporaryLibraryFolder
{
    juce::File folder = juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("GraphTestsOrnaments", "", false);

    ~TemporaryLibraryFolder()
    {
        folder.deleteRecursively();
    }
};

static constexpr int ornamentedPitch = 72;

static std::vector<PlayedNote> playLowerGraceChain(bool ornamentsFirstNode)
{
    TemporaryLibraryFolder     temporary;
    SequenceTreeAudioProcessor processor;
    GraphState&                graph     = processor.document.graphState;
    OrnamentLibraries&         ornaments = processor.document.ornamentLibraries;

    ornaments.load(temporary.folder);

    const juce::ValueTree library  = ornaments.addLibrary("Graph tests", nullptr);
    juce::ValueTree       ornament = ornaments.addOrnament(library, nullptr);
    juce::ValueTree       grace    = OrnamentFigure::addNode(ornament, -1, { 0, 0 }, nullptr);
    const juce::ValueTree host     = OrnamentFigure::addNode(ornament, grace.getProperty(ArsNovaUI::CanvasIdentifiers::Id), { 100, 0 }, nullptr);

    grace.setProperty(ValueTreeIdentifiers::OrnamentOffset,   -1, nullptr);
    grace.setProperty(ValueTreeIdentifiers::OrnamentVelocity, 70, nullptr);

    OrnamentFigure::toggleHost(ornament, host.getProperty(ArsNovaUI::CanvasIdentifiers::Id), nullptr);
    OrnamentFigure::setLastNodeLength(ornament, { 200, 0 }, nullptr);
    OrnamentFigure::publish(ornament, nullptr);

    const int       rootId  = createRoot(graph, 0, 0);
    const int       firstId = createChild(graph, rootId, 100, 0);
    juce::ValueTree first   = graph.getNode(firstId);

    createChild(graph, firstId, 220, 0);

    first.getChildWithName(ValueTreeIdentifiers::MidiNotesData).getChild(0).setProperty(ValueTreeIdentifiers::MidiPitch, ornamentedPitch, nullptr);

    if (ornamentsFirstNode) {
        first.setProperty(ValueTreeIdentifiers::OrnamentUid, ornament.getProperty(ValueTreeIdentifiers::OrnamentUid), nullptr);
    }

    rebuildAndPublish(processor);
    processor.snapshots.publishScript(nullptr);

    return playProcessor(processor);
}

TEST_CASE("an ornamented node plays its figure across its own duration, and the walk keeps its rhythm", "[graph][ornament]")
{
    const std::vector<PlayedNote> plain      = playLowerGraceChain(false);
    const std::vector<PlayedNote> ornamented = playLowerGraceChain(true);
    std::vector<PlayedNote>       expected;

    REQUIRE(plain.size() > 4);
    CHECK(std::ranges::count(plain, ornamentedPitch, &PlayedNote::pitch) > 1);

    for (std::size_t index = 0; index + 1 < plain.size(); ++index) {
        const PlayedNote& note   = plain[index];
        const int         length = plain[index + 1].sample - note.sample;

        if (note.pitch != ornamentedPitch) {
            expected.push_back(note);
            continue;
        }

        expected.push_back({ note.pitch - 1, juce::roundToInt(note.velocity * 0.7), note.sample });
        expected.push_back({ note.pitch, note.velocity, note.sample + length / 3 });
    }

    REQUIRE(ornamented.size() >= expected.size());

    for (std::size_t index = 0; index < expected.size(); ++index) {
        CAPTURE(index);
        CHECK(ornamented[index].pitch    == expected[index].pitch);
        CHECK(ornamented[index].velocity == expected[index].velocity);
        CHECK(std::abs(ornamented[index].sample - expected[index].sample) <= 1);
    }
}

TEST_CASE("Removing a rule folder removes the folders and rules inside it but keeps the live rule", "[rules]")
{
    TraversalRuleState state;

    const int outerId = state.addFolder(0, nullptr).getProperty(ValueTreeIdentifiers::FolderId);
    const int innerId = state.addFolder(outerId, nullptr).getProperty(ValueTreeIdentifiers::FolderId);
    const int keptId  = state.addRule(0, nullptr).getProperty(ArsNovaUI::CanvasIdentifiers::Id);
    const int liveId  = state.addRule(innerId, nullptr).getProperty(ArsNovaUI::CanvasIdentifiers::Id);
    const int goneId  = state.addRule(outerId, nullptr).getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    state.rules.setProperty(ValueTreeIdentifiers::ActiveRuleId, liveId, nullptr);

    state.removeFolder(outerId, nullptr);

    CHECK(state.folders.getNumChildren() == 0);
    CHECK(state.rules.getChildWithProperty(ArsNovaUI::CanvasIdentifiers::Id, keptId).isValid());
    CHECK_FALSE(state.rules.getChildWithProperty(ArsNovaUI::CanvasIdentifiers::Id, goneId).isValid());
    REQUIRE(state.rules.getChildWithProperty(ArsNovaUI::CanvasIdentifiers::Id, liveId).isValid());
    CHECK(static_cast<int>(state.rules.getChildWithProperty(ArsNovaUI::CanvasIdentifiers::Id, liveId).getProperty(ValueTreeIdentifiers::RuleFolderId)) == 0);
}

TEST_CASE("Moving rules and folders keeps their order and never puts a folder inside itself", "[rules]")
{
    TraversalRuleState state;

    const int folderId = state.addFolder(0, nullptr).getProperty(ValueTreeIdentifiers::FolderId);
    const int childId  = state.addFolder(folderId, nullptr).getProperty(ValueTreeIdentifiers::FolderId);
    const int firstId  = state.addRule(0, nullptr).getProperty(ArsNovaUI::CanvasIdentifiers::Id);
    const int movedId  = state.addRule(0, nullptr).getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    state.addRule(0, nullptr);

    state.moveRule(movedId, folderId, firstId, nullptr);

    CHECK(static_cast<int>(state.rules.getChild(0).getProperty(ArsNovaUI::CanvasIdentifiers::Id)) == movedId);
    CHECK(static_cast<int>(state.rules.getChild(0).getProperty(ValueTreeIdentifiers::RuleFolderId)) == folderId);

    state.moveRule(movedId, 0, -1, nullptr);

    CHECK(static_cast<int>(state.rules.getChild(2).getProperty(ArsNovaUI::CanvasIdentifiers::Id)) == movedId);
    CHECK(static_cast<int>(state.rules.getChild(2).getProperty(ValueTreeIdentifiers::RuleFolderId)) == 0);

    state.moveFolder(folderId, childId, -1, nullptr);

    CHECK(static_cast<int>(state.folders.getChildWithProperty(ValueTreeIdentifiers::FolderId, folderId).getProperty(ValueTreeIdentifiers::FolderParentId)) == 0);
    CHECK(state.isInsideFolder(childId, folderId));
    CHECK_FALSE(state.isInsideFolder(folderId, childId));
    CHECK_FALSE(state.isInsideFolder(0, folderId));
}

TEST_CASE("A rule's folder, its path and a folder's rule count follow the folders, and a missing folder counts as the top level", "[rules]")
{
    TraversalRuleState state;

    const int outerId  = state.addFolder(0, nullptr).getProperty(ValueTreeIdentifiers::FolderId);
    const int innerId  = state.addFolder(outerId, nullptr).getProperty(ValueTreeIdentifiers::FolderId);
    const int nestedId = state.addRule(innerId, nullptr).getProperty(ArsNovaUI::CanvasIdentifiers::Id);
    const int strayId  = state.addRule(99, nullptr).getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    state.addRule(outerId, nullptr);

    state.setFolderName(outerId, "outer", nullptr);
    state.setFolderName(innerId, "inner", nullptr);

    state.setRuleName(nestedId, "nested", nullptr);

    CHECK(state.folderOfRule(nestedId) == innerId);
    CHECK(state.folderOfRule(strayId) == 0);
    CHECK(state.parentOfFolder(innerId) == outerId);
    CHECK(state.parentOfFolder(outerId) == 0);
    CHECK(state.countRulesInside(outerId) == 2);
    CHECK(state.countRulesInside(innerId) == 1);
    CHECK(state.pathOf(nestedId) == juce::StringArray { "outer", "inner", "nested" });
    CHECK(state.pathOf(strayId).size() == 1);
}

TEST_CASE("Rule folders are saved with the plugin state and restored", "[rules]")
{
    SequenceTreeAudioProcessor original;
    SequenceTreeAudioProcessor restored;
    juce::MemoryBlock          savedState;

    const int folderId = original.document.traversalRuleState.addFolder(0, nullptr).getProperty(ValueTreeIdentifiers::FolderId);
    const int ruleId   = original.document.traversalRuleState.addRule(folderId, nullptr).getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    original.document.traversalRuleState.setFolderName(folderId, "Walks", nullptr);

    original.getStateInformation(savedState);

    const int savedStateSize = static_cast<int>(savedState.getSize());

    restored.setStateInformation(savedState.getData(), savedStateSize);

    REQUIRE(restored.document.traversalRuleState.folders.getNumChildren() == 1);
    CHECK(restored.document.traversalRuleState.folders.getChild(0).getProperty(ValueTreeIdentifiers::FolderName).toString() == "Walks");
    CHECK(static_cast<int>(restored.document.traversalRuleState.rules.getChildWithProperty(ArsNovaUI::CanvasIdentifiers::Id, ruleId).getProperty(ValueTreeIdentifiers::RuleFolderId)) == folderId);
    CHECK(static_cast<int>(restored.document.traversalRuleState.addFolder(0, nullptr).getProperty(ValueTreeIdentifiers::FolderId)) == folderId + 1);
}

TEST_CASE("an orphaned note restarts its own walk, not the walk of the note swapped into its place", "[audio]")
{
    constexpr int childOffset   = 100;
    constexpr int deletedNodeId = 999;
    constexpr int orphanedRunId = 1;
    constexpr int keptRunId     = 2;
    constexpr int poolCapacity  = 4;
    constexpr int blockSize     = 512;

    constexpr double sampleRate        = 48000.0;
    constexpr double noteLengthSamples = 1.0e9;

    SequenceTreeAudioProcessor processor;

    GraphState&   graph        = processor.document.graphState;
    EventManager& eventManager = processor.playback.eventManager;

    TraversalPool pool(poolCapacity, NodeRowSlab::previewRowCapacity, NativeTraversalRule::instance());

    juce::MidiBuffer midi;

    NoteScheduler::ActiveNote orphanedNote;
    NoteScheduler::ActiveNote keptNote;

    const int rootId  = createRoot(graph, 0, 0);
    const int childId = createChild(graph, rootId, childOffset, 0);

    const GraphSnapshot::NodeMap& nodes = rebuildAndPublish(processor);

    const GraphSnapshot::Node* const rootNode = nodes.find(rootId);

    const DispatchContext context { nodes, pool, midi, sampleRate };

    REQUIRE(rootNode != nullptr);
    REQUIRE(!rootNode->traversals.empty());

    processor.prepareToPlay(sampleRate, blockSize);

    TraversalPool::Instance* const orphanedWalk = pool.acquire(orphanedRunId, rootId, rootNode->traversals.front());
    TraversalPool::Instance* const keptWalk     = pool.acquire(keptRunId, rootId, rootNode->traversals.front());

    REQUIRE(orphanedWalk != nullptr);
    REQUIRE(keptWalk != nullptr);

    orphanedWalk->logic.primary.target = deletedNodeId;
    orphanedWalk->logic.state          = TraversalLogic::TraversalState::Active;

    keptWalk->logic.primary.target = childId;
    keptWalk->logic.state          = TraversalLogic::TraversalState::Active;

    orphanedNote.runId            = orphanedRunId;
    orphanedNote.nodeId           = deletedNodeId;
    orphanedNote.remainingSamples = noteLengthSamples;

    keptNote.runId            = keptRunId;
    keptNote.nodeId           = childId;
    keptNote.remainingSamples = noteLengthSamples;

    eventManager.scheduler.activeNotes.push_back(orphanedNote);
    eventManager.scheduler.activeNotes.push_back(keptNote);

    eventManager.processEvents(blockSize, context);

    CHECK(orphanedWalk->logic.primary.target != deletedNodeId);
    CHECK(keptWalk->logic.primary.target == childId);
}

TEST_CASE("a connection trigger whose target root was deleted is dropped without restarting the walk that fired it", "[audio]")
{
    constexpr int childOffset       = 100;
    constexpr int deletedRootId     = 999;
    constexpr int runId             = 1;
    constexpr int poolCapacity      = 4;
    constexpr int blockSize         = 512;
    constexpr int expectedStepNotes = 1;

    constexpr double sampleRate        = 48000.0;
    constexpr double noteLengthSamples = 1.0e9;

    SequenceTreeAudioProcessor processor;

    GraphState&   graph        = processor.document.graphState;
    EventManager& eventManager = processor.playback.eventManager;

    TraversalPool pool(poolCapacity, NodeRowSlab::previewRowCapacity, NativeTraversalRule::instance());

    juce::MidiBuffer midi;

    NoteScheduler::ActiveNote steppingNote;
    NoteScheduler::ActiveNote connectionTrigger;

    const int rootId  = createRoot(graph, 0, 0);
    const int childId = createChild(graph, rootId, childOffset, 0);

    const GraphSnapshot::NodeMap& nodes = rebuildAndPublish(processor);

    const GraphSnapshot::Node* const rootNode = nodes.find(rootId);

    const DispatchContext context { nodes, pool, midi, sampleRate };

    auto isStepNoteOfWalk = [](const NoteScheduler::ActiveNote& note) { return note.runId == runId && ! note.isConnectionTrigger; };

    REQUIRE(rootNode != nullptr);
    REQUIRE(!rootNode->traversals.empty());

    processor.prepareToPlay(sampleRate, blockSize);

    TraversalPool::Instance* const walk = pool.acquire(runId, rootId, rootNode->traversals.front());

    REQUIRE(walk != nullptr);

    walk->logic.primary.target = childId;
    walk->logic.state          = TraversalLogic::TraversalState::Active;

    steppingNote.runId            = runId;
    steppingNote.nodeId           = childId;
    steppingNote.remainingSamples = noteLengthSamples;

    connectionTrigger.runId               = runId;
    connectionTrigger.nodeId              = deletedRootId;
    connectionTrigger.nodeType            = NodeInfo::Kind::Root;
    connectionTrigger.isConnectionTrigger = true;
    connectionTrigger.remainingSamples    = noteLengthSamples;

    eventManager.scheduler.activeNotes.push_back(steppingNote);
    eventManager.scheduler.activeNotes.push_back(connectionTrigger);

    eventManager.processEvents(blockSize, context);

    const auto stepNotes = std::ranges::count_if(eventManager.scheduler.activeNotes, isStepNoteOfWalk);

    CHECK(walk->logic.primary.target == childId);
    CHECK(stepNotes == expectedStepNotes);
}

TEST_CASE("preparing to play again keeps the per-node counts of the walks that carry on through it", "[playback]")
{
    constexpr int blockSize    = 512;
    constexpr int changedBlock = 256;
    constexpr int runId        = 1;
    constexpr int countSoFar   = 3;

    constexpr double sampleRate = 48000.0;

    SequenceTreeAudioProcessor processor;

    GraphState&    graph = processor.document.graphState;
    TraversalPool& walks = processor.playback.traversalSession.traversals;

    const int rootId  = createRoot(graph, 0, 0);
    const int childId = createChild(graph, rootId, 100, 0);

    const GraphSnapshot::NodeMap& nodes = rebuildAndPublish(processor);

    const GraphSnapshot::Node* const rootNode = nodes.find(rootId);

    REQUIRE(rootNode != nullptr);
    REQUIRE(!rootNode->traversals.empty());

    processor.prepareToPlay(sampleRate, blockSize);

    TraversalPool::Instance* const walk = walks.acquire(runId, rootId, rootNode->traversals.front());

    REQUIRE(walk != nullptr);

    walk->logic.childSelector.nodeState.set(NodeStateSlot::Count, childId, countSoFar);

    processor.prepareToPlay(sampleRate, changedBlock);

    REQUIRE(walks.find(runId) == walk);
    CHECK(walk->logic.childSelector.nodeState.get(NodeStateSlot::Count, childId) == countSoFar);
}

TEST_CASE("a replay that is not heard leaves the block's MIDI room to the notes that are", "[playback]")
{
    constexpr int blockSize = 512;

    constexpr double sampleRate    = 48000.0;
    constexpr double replaySeconds = 60.0;

    SequenceTreeAudioProcessor processor;

    TraversalSession& session = processor.playback.traversalSession;
    NoteBudget&       budget  = processor.playback.noteBudget;

    juce::MidiBuffer midi;

    const double replaySamples = replaySeconds * sampleRate;

    addPlayedChain(processor);

    processor.prepareToPlay(sampleRate, blockSize);

    const Snapshot* const snapshot = processor.snapshots.getPublished();

    const DispatchContext context { *snapshot->globalNodes, session.traversals, midi, sampleRate };

    budget.blockBytes        = 0;
    session.renderingOffline = true;

    session.beginReplay(context, replaySamples);
    session.continueReplay(context, snapshot->generation, blockSize, true);

    REQUIRE(session.playback == TraversalSession::Playback::Live);
    CHECK(budget.blockBytes == 0);
}

TEST_CASE("starting the host after a replay made while it was stopped plays on from the replayed walk without replaying again", "[playback]")
{
    constexpr int blockSize = 512;

    constexpr double sampleRate = 48000.0;
    constexpr double hostBpm    = 120.0;
    constexpr double jumpedPpq  = 16.0;

    SequenceTreeAudioProcessor processor;

    PlaybackEngine&   playback = processor.playback;
    TraversalSession& session  = playback.traversalSession;

    HostPlayHead playHead;

    juce::MidiBuffer midi;

    std::vector<int> replayedRunIds;
    std::vector<int> resumedRunIds;

    const PlaybackEngine::BlockInfo block { .playHead = &playHead, .numSamples = blockSize, .followsHost = true, .syncedToHost = true, .offline = true };

    addPlayedChain(processor);

    processor.prepareToPlay(sampleRate, blockSize);

    playHead.position.setBpm(hostBpm);
    playHead.position.setIsPlaying(false);
    playHead.position.setPpqPosition(0.0);

    playback.processBlock(processor.snapshots.getPublished(), midi, block);

    playHead.position.setPpqPosition(jumpedPpq);

    playback.processBlock(processor.snapshots.getPublished(), midi, block);

    for (const auto& [runId, instance] : session.traversals.entries()) {
        replayedRunIds.push_back(runId);
    }

    playHead.position.setIsPlaying(true);

    playback.processBlock(processor.snapshots.getPublished(), midi, block);

    for (const auto& [runId, instance] : session.traversals.entries()) {
        resumedRunIds.push_back(runId);
    }

    REQUIRE_FALSE(replayedRunIds.empty());
    CHECK(session.playback == TraversalSession::Playback::Live);
    CHECK(resumedRunIds == replayedRunIds);
}

TEST_CASE("a note that finds every note slot taken raises the dropped-notes warning", "[playback]")
{
    constexpr int playedNodeId = 1;

    constexpr double sampleRate = 48000.0;

    SequenceTreeAudioProcessor processor;

    NoteScheduler& scheduler = processor.playback.eventManager.scheduler;
    NoteBudget&    budget    = processor.playback.noteBudget;

    TraversalPool pool(1, 1, NativeTraversalRule::instance());

    juce::MidiBuffer midi;

    GraphSnapshot::NodeMap nodes;
    GraphSnapshot::Node    node;

    NoteScheduler::ActiveNote  heldNote;
    NoteScheduler::NoteTiming  timing;
    NoteScheduler::NoteVoicing voicing;

    const DispatchContext context { nodes, pool, midi, sampleRate };

    const std::size_t noteSlots = scheduler.activeNotes.capacity();

    node.nodeID    = playedNodeId;
    heldNote.sound = NoteScheduler::Sound::Silent;

    scheduler.activeNotes.assign(noteSlots, heldNote);

    budget.notesDropped = false;

    scheduler.scheduleNote(node, NoteScheduler::NoteRole::Stepping, NoteScheduler::NoteTrigger::Step, timing, context, voicing);

    CHECK(budget.notesDropped);
}

TEST_CASE("a script's pitch and velocity reach a node that holds no notes of its own", "[playback]")
{
    constexpr int playedNodeId   = 1;
    constexpr int scriptPitch    = 70;
    constexpr int scriptVelocity = 90;

    constexpr double sampleRate = 48000.0;

    SequenceTreeAudioProcessor processor;

    NoteScheduler& scheduler = processor.playback.eventManager.scheduler;

    TraversalPool pool(1, 1, NativeTraversalRule::instance());

    juce::MidiBuffer midi;

    GraphSnapshot::NodeMap nodes;
    GraphSnapshot::Node    node;

    NoteScheduler::NoteTiming  timing;
    NoteScheduler::NoteVoicing voicing;

    const DispatchContext context { nodes, pool, midi, sampleRate };

    node.nodeID              = playedNodeId;
    voicing.pitchOverride    = scriptPitch;
    voicing.velocityOverride = scriptVelocity;

    scheduler.scheduleNote(node, NoteScheduler::NoteRole::Stepping, NoteScheduler::NoteTrigger::Step, timing, context, voicing);

    REQUIRE_FALSE(scheduler.activeNotes.empty());
    CHECK(scheduler.activeNotes.back().event.pitch == scriptPitch);
    CHECK(scheduler.activeNotes.back().event.velocity == scriptVelocity);
}

TEST_CASE("a walk whose next note finds every note slot taken ends instead of waiting for a note that never sounds", "[playback]")
{
    constexpr int runId        = 1;
    constexpr int poolCapacity = 4;
    constexpr int blockSize    = 512;

    constexpr double sampleRate = 48000.0;

    SequenceTreeAudioProcessor processor;

    GraphState&   graph        = processor.document.graphState;
    EventManager& eventManager = processor.playback.eventManager;

    TraversalPool pool(poolCapacity, NodeRowSlab::previewRowCapacity, NativeTraversalRule::instance());

    juce::MidiBuffer midi;

    NoteScheduler::ActiveNote heldNote;

    const int rootId = createRoot(graph, 0, 0);

    const GraphSnapshot::NodeMap& nodes = rebuildAndPublish(processor);

    const GraphSnapshot::Node* const rootNode = nodes.find(rootId);

    const DispatchContext context { nodes, pool, midi, sampleRate };

    REQUIRE(rootNode != nullptr);
    REQUIRE(!rootNode->traversals.empty());

    processor.prepareToPlay(sampleRate, blockSize);

    TraversalPool::Instance* const walk = pool.acquire(runId, rootId, rootNode->traversals.front());

    REQUIRE(walk != nullptr);

    walk->logic.begin(nodes, rootId, rootNode->graphLoopLimit);

    const std::size_t noteSlots = eventManager.scheduler.activeNotes.capacity();

    heldNote.sound = NoteScheduler::Sound::Silent;

    eventManager.scheduler.activeNotes.assign(noteSlots, heldNote);

    eventManager.dispatcher.pushNote(*rootNode, runId, context, 0.0);

    CHECK(pool.find(runId) == nullptr);
}

TEST_CASE("a note a script played on another node repeats that node, not the node the walk stands on", "[playback]")
{
    constexpr int childOffset   = 100;
    constexpr int runId         = 1;
    constexpr int poolCapacity  = 4;
    constexpr int blockSize     = 512;
    constexpr int repeatedTimes = 2;

    constexpr double sampleRate = 48000.0;

    SequenceTreeAudioProcessor processor;

    GraphState&   graph        = processor.document.graphState;
    EventManager& eventManager = processor.playback.eventManager;

    TraversalPool pool(poolCapacity, NodeRowSlab::previewRowCapacity, NativeTraversalRule::instance());

    juce::MidiBuffer midi;

    NoteScheduler::ActiveNote playedNote;

    const int rootId     = createRoot(graph, 0, 0);
    const int standingId = createChild(graph, rootId, childOffset, 0);
    const int playedId   = createChild(graph, rootId, childOffset, childOffset);

    auto isNoteOfPlayedNode = [playedId](const NoteScheduler::ActiveNote& note) { return note.nodeId == playedId; };

    graph.getNode(playedId).setProperty(ValueTreeIdentifiers::RepeatValue, repeatedTimes, nullptr);

    const GraphSnapshot::NodeMap& nodes = rebuildAndPublish(processor);

    const GraphSnapshot::Node* const rootNode = nodes.find(rootId);

    const DispatchContext context { nodes, pool, midi, sampleRate };

    REQUIRE(rootNode != nullptr);
    REQUIRE(!rootNode->traversals.empty());

    processor.prepareToPlay(sampleRate, blockSize);

    TraversalPool::Instance* const walk = pool.acquire(runId, rootId, rootNode->traversals.front());

    REQUIRE(walk != nullptr);

    walk->logic.primary.target = standingId;
    walk->logic.state          = TraversalLogic::TraversalState::Active;

    playedNote.runId  = runId;
    playedNote.nodeId = playedId;

    eventManager.dispatcher.handleExpiredNote(playedNote, 0.0, context);

    CHECK(std::ranges::any_of(eventManager.scheduler.activeNotes, isNoteOfPlayedNode));
}

TEST_CASE("a chord wider than a block's MIDI room drops its extra voices, stays inside the host's reserve and leaves no note sounding", "[playback]")
{
    constexpr double sampleRate       = 48000.0;
    constexpr int    blockSize        = 512;
    constexpr int    playedBlocks     = 50;
    constexpr int    stoppedBlocks    = 5;
    constexpr int    chordVoices      = 400;
    constexpr int    voiceSpacing     = 10;

    SequenceTreeAudioProcessor processor;
    GraphState& graph = processor.document.graphState;

    HostPlayHead             playHead;
    juce::AudioBuffer<float> buffer(2, blockSize);
    juce::MidiBuffer         midi;

    int noteOns           = 0;
    int noteOffs          = 0;
    int largestBlockBytes = 0;

    double ppq = 0.0;

    const int rootId = createRoot(graph, 0, 0);

    for (int voice = 1; voice <= chordVoices; ++voice) {
        const int voiceY = voice * voiceSpacing;

        createChild(graph, rootId, 0, voiceY);
    }

    rebuildAndPublish(processor);

    playHead.position.setIsPlaying(true);
    playHead.position.setBpm(120.0);

    processor.setPlayHead(&playHead);
    processor.prepareToPlay(sampleRate, blockSize);

    midi.ensureSize(NoteBudget::hostReserveBytes);

    auto playBlocks = [&](int blockCount) {
        for (int block = 0; block < blockCount; ++block) {
            playHead.position.setPpqPosition(ppq);
            processor.processBlock(buffer, midi);

            if (playHead.position.getIsPlaying()) {
                ppq += blockSize / sampleRate * *playHead.position.getBpm() / 60.0;
            }

            largestBlockBytes = juce::jmax(largestBlockBytes, midi.data.size());

            for (const auto event : midi) {
                if (event.getMessage().isNoteOn()) {
                    ++noteOns;
                }

                if (event.getMessage().isNoteOff()) {
                    ++noteOffs;
                }
            }
        }
    };

    playBlocks(playedBlocks);

    playHead.position.setIsPlaying(false);
    playBlocks(stoppedBlocks);

    processor.setPlayHead(nullptr);

    CHECK(noteOns > 0);
    CHECK(noteOns < chordVoices);
    CHECK(noteOffs == noteOns);
    CHECK(largestBlockBytes <= NoteBudget::hostReserveBytes);
    CHECK(processor.bridge.notesDropped.load());
}

TEST_CASE("a block with more notes due than it may work through plays the rest at the start of the next block and raises the late-notes flag", "[playback]")
{
    constexpr int blockSize   = 512;
    constexpr int playedPitch = 60;

    constexpr double sampleRate       = 48000.0;
    constexpr double earlyVoiceSample = 10.0;
    constexpr double lateVoiceSample  = 20.0;

    constexpr std::size_t earlyVoiceCount = EventManager::maxEventsPerBlock;

    SequenceTreeAudioProcessor processor;

    GraphState&   graph        = processor.document.graphState;
    EventManager& eventManager = processor.playback.eventManager;
    NoteBudget&   budget       = processor.playback.noteBudget;

    TraversalPool pool(1, 1, NativeTraversalRule::instance());

    juce::MidiBuffer firstBlockMidi;
    juce::MidiBuffer secondBlockMidi;

    NoteScheduler::ActiveNote earlyVoice;
    NoteScheduler::ActiveNote lateVoice;

    const int rootId = createRoot(graph, 0, 0);

    const GraphSnapshot::NodeMap& nodes = rebuildAndPublish(processor);

    const DispatchContext firstBlock  { nodes, pool, firstBlockMidi, sampleRate };
    const DispatchContext secondBlock { nodes, pool, secondBlockMidi, sampleRate };

    processor.prepareToPlay(sampleRate, blockSize);

    earlyVoice.role             = NoteScheduler::NoteRole::ChordVoice;
    earlyVoice.nodeId           = rootId;
    earlyVoice.remainingSamples = earlyVoiceSample;
    earlyVoice.sound            = NoteScheduler::Sound::Silent;

    lateVoice.role             = NoteScheduler::NoteRole::ChordVoice;
    lateVoice.nodeId           = rootId;
    lateVoice.remainingSamples = lateVoiceSample;
    lateVoice.event.pitch      = playedPitch;

    eventManager.scheduler.activeNotes.assign(earlyVoiceCount, earlyVoice);

    eventManager.scheduler.activeNotes.push_back(lateVoice);

    budget.soundingNotes  = 1;
    budget.eventsDeferred = false;

    eventManager.processEvents(blockSize, firstBlock);

    CHECK(budget.eventsDeferred);
    CHECK(firstBlockMidi.isEmpty());
    REQUIRE(eventManager.scheduler.activeNotes.size() == 1);

    budget.eventsDeferred = false;

    eventManager.processEvents(blockSize, secondBlock);

    CHECK_FALSE(budget.eventsDeferred);
    CHECK(eventManager.scheduler.activeNotes.empty());
    REQUIRE(secondBlockMidi.getNumEvents() == 1);
    CHECK(secondBlockMidi.getFirstEventTime() == 0);
}

TEST_CASE("a block whose notes due fill exactly the passes it may make raises no late-notes flag", "[playback]")
{
    constexpr int blockSize = 512;

    constexpr double sampleRate       = 48000.0;
    constexpr double earlyVoiceSample = 10.0;

    constexpr std::size_t dueVoiceCount = EventManager::maxEventsPerBlock;

    SequenceTreeAudioProcessor processor;

    GraphState&   graph        = processor.document.graphState;
    EventManager& eventManager = processor.playback.eventManager;
    NoteBudget&   budget       = processor.playback.noteBudget;

    TraversalPool pool(1, 1, NativeTraversalRule::instance());

    juce::MidiBuffer midi;

    NoteScheduler::ActiveNote dueVoice;

    const int rootId = createRoot(graph, 0, 0);

    const GraphSnapshot::NodeMap& nodes = rebuildAndPublish(processor);

    const DispatchContext context { nodes, pool, midi, sampleRate };

    processor.prepareToPlay(sampleRate, blockSize);

    dueVoice.role             = NoteScheduler::NoteRole::ChordVoice;
    dueVoice.nodeId           = rootId;
    dueVoice.remainingSamples = earlyVoiceSample;
    dueVoice.sound            = NoteScheduler::Sound::Silent;

    eventManager.scheduler.activeNotes.assign(dueVoiceCount, dueVoice);

    budget.eventsDeferred = false;

    eventManager.processEvents(blockSize, context);

    CHECK_FALSE(budget.eventsDeferred);
    CHECK(eventManager.scheduler.activeNotes.empty());
}

TEST_CASE("a played block with more notes due than it may work through raises the late-notes warning on the bridge", "[playback]")
{
    constexpr int blockSize = 512;

    constexpr double sampleRate       = 48000.0;
    constexpr double hostBpm          = 120.0;
    constexpr double secondsPerMinute = 60.0;
    constexpr double earlyVoiceSample = 10.0;
    constexpr double secondBlockPpq   = blockSize / sampleRate * hostBpm / secondsPerMinute;

    constexpr std::size_t dueVoiceCount = EventManager::maxEventsPerBlock + 1;

    SequenceTreeAudioProcessor processor;

    GraphState&                             graph       = processor.document.graphState;
    std::vector<NoteScheduler::ActiveNote>& activeNotes =processor.playback.eventManager.scheduler.activeNotes;

    HostPlayHead             playHead;
    juce::AudioBuffer<float> buffer(2, blockSize);
    juce::MidiBuffer         midi;

    NoteScheduler::ActiveNote dueVoice;

    const int rootId = createRoot(graph, 0, 0);

    rebuildAndPublish(processor);

    playHead.position.setIsPlaying(true);
    playHead.position.setBpm(hostBpm);
    playHead.position.setPpqPosition(0.0);

    processor.setPlayHead(&playHead);
    processor.prepareToPlay(sampleRate, blockSize);

    midi.ensureSize(NoteBudget::hostReserveBytes);

    processor.processBlock(buffer, midi);

    processor.bridge.eventsDeferred.store(false);

    dueVoice.role             = NoteScheduler::NoteRole::ChordVoice;
    dueVoice.nodeId           = rootId;
    dueVoice.remainingSamples = earlyVoiceSample;
    dueVoice.sound            = NoteScheduler::Sound::Silent;

    activeNotes.insert(activeNotes.end(), dueVoiceCount, dueVoice);

    playHead.position.setPpqPosition(secondBlockPpq);

    processor.processBlock(buffer, midi);

    processor.setPlayHead(nullptr);

    CHECK(processor.bridge.eventsDeferred.load());
}
