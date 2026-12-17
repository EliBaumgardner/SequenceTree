#include <ArsNovaUI/Canvas/NodeManager.h>
#include <catch2/catch_test_macros.hpp>
#include <juce_audio_processors/juce_audio_processors.h>

import SequenceTree.Core;
import SequenceTree.Editor;
import SequenceTree.EditorTestSupport;
import SequenceTree.Processor;
import SequenceTree.Standard;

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
