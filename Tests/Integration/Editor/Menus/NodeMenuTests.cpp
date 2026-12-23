import "Libraries/JuceInterface.h";
import "Support/Catch2.h";
import SequenceTree.Core;
import SequenceTree.Editor;
import SequenceTree.EditorTestSupport;
import SequenceTree.Processor;
import SequenceTree.ProcessorTestSupport;
import std;

static KitUI::LabeledEditor* findField(juce::Component& component, const juce::String& caption)
{
    for (juce::Component* child : component.getChildren()) {
        auto* const field = dynamic_cast<KitUI::LabeledEditor*>(child);

        if (field != nullptr && field->label.getText() == caption) {
            return field;
        }

        if (KitUI::LabeledEditor* const nested = findField(*child, caption); nested != nullptr) {
            return nested;
        }
    }

    return nullptr;
}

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

    graph.getNode(rootId).setProperty(ValueTreeIdentifiers::LoopLimit, rootPasses, nullptr);
    graph.getNode(childId).setProperty(ValueTreeIdentifiers::SubLoopCountLimit, branchPasses, nullptr);

    workspace.nodeCanvas.handleAsyncUpdate();

    KitUI::CanvasNode* const root  = workspace.nodeCanvas.nodeManager.find(rootId);
    KitUI::CanvasNode* const child = workspace.nodeCanvas.nodeManager.find(childId);

    KitUI::LabeledEditor* const subLoops = findField(workspace.nodeMenu, "SUB");

    REQUIRE(subLoops != nullptr);

    root->onSelected(root, true);

    CHECK(static_cast<int>(subLoops->editor.boundValue.getValue()) == rootPasses);

    child->onSelected(child, true);

    CHECK(static_cast<int>(subLoops->editor.boundValue.getValue()) == branchPasses);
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
