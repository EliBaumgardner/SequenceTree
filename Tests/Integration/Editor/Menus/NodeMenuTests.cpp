import "JuceKit/JuceInterface.h";
import "JuceKit/Catch2.h";
import JuceKit.Core;
import SequenceTree.Core;
import SequenceTree.Editor;
import SequenceTree.EditorTestSupport;
import SequenceTree.Processor;
import SequenceTree.ProcessorTestSupport;
import std;

TEST_CASE("the SUB field edits the loop limit of a root and the sub-loop count of any other node", "[editor][menu]")
{
    static constexpr int rootPasses   = 3;
    static constexpr int branchPasses = 5;

    const std::unique_ptr<SequenceTreeAudioProcessor> processor = makeProcessor(juce::AudioProcessor::wrapperType_Standalone);
    const std::unique_ptr<juce::AudioProcessorEditor> editor(processor->createEditor());

    REQUIRE(editor != nullptr);

    EditorWorkspace& workspace = static_cast<SequenceTreeAudioProcessorEditor&>(*editor).workspace;
    GraphState&      graph     = processor->document.graphState;

    const int rootId  = createRoot(graph, 0, 0);
    const int childId = createChild(graph, rootId, 100, 0);

    graph.nodeIndex.find(rootId).setProperty(ValueTreeIdentifiers::LoopLimit, rootPasses, nullptr);
    graph.nodeIndex.find(childId).setProperty(ValueTreeIdentifiers::SubLoopCountLimit, branchPasses, nullptr);

    workspace.nodeCanvas.handleAsyncUpdate();

    KitUI::CanvasNode* const root  = workspace.nodeCanvas.nodeManager.find(rootId);
    KitUI::CanvasNode* const child = workspace.nodeCanvas.nodeManager.find(childId);

    const auto isSubLoopField = [](KitUI::ValueEditor& editor) { return editor.getTitle() == "SUB"; };

    KitUI::ValueEditor* const subLoops = KitUI::findComponent<KitUI::ValueEditor>(workspace.nodeMenu, isSubLoopField);

    REQUIRE(subLoops != nullptr);

    root->onSelected(root, true);

    CHECK(static_cast<int>(subLoops->boundValue.getValue()) == rootPasses);

    child->onSelected(child, true);

    CHECK(static_cast<int>(subLoops->boundValue.getValue()) == branchPasses);
}

TEST_CASE("the note panel closes when its note is removed and when the canvas is built again from the patch", "[editor][menu]")
{
    const std::unique_ptr<SequenceTreeAudioProcessor> processor = makeProcessor(juce::AudioProcessor::wrapperType_Standalone);
    const std::unique_ptr<juce::AudioProcessorEditor> editor(processor->createEditor());

    REQUIRE(editor != nullptr);

    EditorWorkspace& workspace = static_cast<SequenceTreeAudioProcessorEditor&>(*editor).workspace;
    GraphState&      graph     = processor->document.graphState;

    const int rootId  = createRoot(graph, 0, 0);
    const int childId = createChild(graph, rootId, 100, 0);

    workspace.nodeCanvas.handleAsyncUpdate();

    KitUI::PropertyPanel* const panel = KitUI::findComponent<KitUI::PropertyPanel>(workspace.nodeMenu, [](KitUI::PropertyPanel&) { return true; });

    REQUIRE(panel != nullptr);

    workspace.nodeCanvas.nodeManager.find(childId)->setSelectVisual(true);

    const bool shownForChild = panel->isVisible();

    graph.removeNode(childId, JuceKit::Edit::untracked);

    workspace.nodeCanvas.handleAsyncUpdate();

    const bool shownAfterRemoval = panel->isVisible();

    workspace.nodeCanvas.nodeManager.find(rootId)->setSelectVisual(true);

    const bool shownForRoot = panel->isVisible();

    workspace.nodeCanvas.rebuildFromNodeMap(graph.nodeMap);

    CHECK(shownForChild);
    CHECK_FALSE(shownAfterRemoval);
    CHECK(shownForRoot);
    CHECK_FALSE(panel->isVisible());
}

TEST_CASE("the note menu's colour swatch follows the note when a picked colour is undone", "[editor][menu]")
{
    const std::unique_ptr<SequenceTreeAudioProcessor> processor = makeProcessor(juce::AudioProcessor::wrapperType_Standalone);
    const std::unique_ptr<juce::AudioProcessorEditor> editor(processor->createEditor());

    REQUIRE(editor != nullptr);

    EditorWorkspace& workspace = static_cast<SequenceTreeAudioProcessorEditor&>(*editor).workspace;
    GraphState&      graph     = processor->document.graphState;

    const juce::Colour picked = juce::Colours::green;

    const int rootId  = createRoot(graph, 0, 0);
    const int childId = createChild(graph, rootId, 100, 0);

    workspace.nodeCanvas.handleAsyncUpdate();

    KitUI::ColourSelector* const swatch = KitUI::findComponent<KitUI::ColourSelector>(workspace.nodeMenu, [](KitUI::ColourSelector&) { return true; });

    const Node* const note = static_cast<const Node*>(workspace.nodeCanvas.nodeManager.find(childId));

    REQUIRE(swatch != nullptr);
    REQUIRE(note != nullptr);

    workspace.nodeCanvas.nodeManager.find(childId)->setSelectVisual(true);

    const juce::Colour unpicked = note->nodeColour;

    processor->document.undoManager.beginNewTransaction();

    swatch->picker.onColourPicked(picked);

    const juce::Colour swatchAfterPick = swatch->colour;

    processor->document.undoManager.undo();

    CHECK(swatchAfterPick == picked);
    CHECK(note->nodeColour == unpicked);
    CHECK(swatch->colour == unpicked);
}

TEST_CASE("a node menu stops listening for node selection when it is destroyed", "[editor][menu]")
{
    const std::unique_ptr<SequenceTreeAudioProcessor> processor = makeProcessor(juce::AudioProcessor::wrapperType_Standalone);
    const std::unique_ptr<juce::AudioProcessorEditor> editor(processor->createEditor());

    REQUIRE(editor != nullptr);

    NodeCanvas& canvas = static_cast<SequenceTreeAudioProcessorEditor&>(*editor).workspace.nodeCanvas;

    const auto listenersBefore = canvas.nodeManager.nodeSelectedListeners.size();

    {
        NodeMenu nodeMenu(canvas.nodeManager, processor->document.graphState, processor->document.colourPresets, processor->document.undoManager);

        CHECK(canvas.nodeManager.nodeSelectedListeners.size() == listenersBefore + 1);
    }

    CHECK(canvas.nodeManager.nodeSelectedListeners.size() == listenersBefore);
}
