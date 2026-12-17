#include <catch2/catch_test_macros.hpp>
#include <juce_audio_processors/juce_audio_processors.h>

#include <cstddef>
#include <functional>
#include <memory>

import SequenceTree.Core;
import SequenceTree.Processor;
import SequenceTree.Editor;
import SequenceTree.ProcessorTestSupport;
import SequenceTree.EditorTestSupport;

template <typename ComponentType>
static ComponentType* findComponentOfType(juce::Component& root)
{
    if (ComponentType* const found = dynamic_cast<ComponentType*>(&root)) {
        return found;
    }

    for (juce::Component* const child : root.getChildren()) {
        if (ComponentType* const found = findComponentOfType<ComponentType>(*child)) {
            return found;
        }
    }

    return nullptr;
}

TEST_CASE("a traversal colour picked in the traversal menu is one undo step", "[editor][menu][undo]")
{
    const std::unique_ptr<SequenceTreeAudioProcessor> processor = makeProcessor(juce::AudioProcessor::wrapperType_Standalone);
    const std::unique_ptr<juce::AudioProcessorEditor> editor(processor->createEditor());

    REQUIRE(editor != nullptr);

    SequenceTreeAudioProcessorEditor& sequenceTreeEditor = static_cast<SequenceTreeAudioProcessorEditor&>(*editor);
    GraphState&                       graph              = processor->document.graphState;

    const juce::Point<int> origin = visibleWorldOrigin(sequenceTreeEditor.workspace.nodeCanvas);

    createRoot(graph, origin.x, origin.y);

    sequenceTreeEditor.workspace.nodeCanvas.handleAsyncUpdate();

    TraversalMenu* const traversalMenu = findComponentOfType<TraversalMenu>(*editor);

    REQUIRE(traversalMenu != nullptr);
    REQUIRE(graph.traversals.map.getNumChildren() > 0);

    const juce::ValueTree traversalData = graph.traversals.map.getChild(0);

    const int traversalId = traversalData.getProperty(ValueTreeIdentifiers::TraversalId);

    traversalMenu->selectTraversal(traversalId);

    const juce::String originalColour = traversalData.getProperty(ValueTreeIdentifiers::TraversalColour).toString();
    const juce::String pickedColour   = juce::Colours::red.toString();

    REQUIRE(originalColour != pickedColour);

    processor->document.undoManager.beginNewTransaction();

    traversalMenu->colourSelector.onColourPicked(juce::Colours::red);

    CHECK(traversalData.getProperty(ValueTreeIdentifiers::TraversalColour).toString() == pickedColour);

    processor->document.undoManager.undo();

    CHECK(traversalData.getProperty(ValueTreeIdentifiers::TraversalColour).toString() == originalColour);
}
