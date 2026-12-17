#include <ArsNovaUI/Canvas/CanvasArrow.h>
#include <ArsNovaUI/Canvas/CanvasController.h>
#include <ArsNovaUI/Canvas/CanvasDocument.h>
#include <ArsNovaUI/Canvas/CanvasHitTester.h>
#include <ArsNovaUI/Canvas/CanvasNode.h>
#include <ArsNovaUI/Canvas/EditCanvas.h>
#include <ArsNovaUI/Canvas/NodeManager.h>
#include <catch2/catch_test_macros.hpp>
#include <juce_audio_processors/juce_audio_processors.h>

#include <cstddef>
#include <memory>

import SequenceTree.Core;
import SequenceTree.Processor;
import SequenceTree.Editor;
import SequenceTree.ProcessorTestSupport;
import SequenceTree.EditorTestSupport;

TEST_CASE("leaving Paint or closing its controller stops a held brush", "[editor][paint]")
{
    GestureCanvas fixture;

    NodeCanvas& canvas = fixture.canvas;

    const juce::Point<float> point { visibleInset, visibleInset };

    {
        NodeController controller(canvas, fixture.document, fixture.notePreview, fixture.processor.document.ornamentLibraries, fixture.processor.document.clipboard);

        canvas.setActiveTool(NodeCanvas::CanvasTool::Paint);

        canvas.valueField.paintStroke(point, true);

        REQUIRE(canvas.valueField.isTimerRunning());

        canvas.setActiveTool(NodeCanvas::CanvasTool::None);

        CHECK_FALSE(canvas.valueField.isTimerRunning());

        canvas.setActiveTool(NodeCanvas::CanvasTool::Paint);

        canvas.valueField.paintStroke(point, true);

        REQUIRE(canvas.valueField.isTimerRunning());
    }

    CHECK_FALSE(canvas.valueField.isTimerRunning());

    canvas.valueField.renderer.image = {};
    canvas.valueField.refresh();

    CHECK_FALSE(canvas.valueField.renderer.image.isValid());
}

static PaintSettingsPane* findPaintSettingsPane(juce::Component& root)
{
    if (PaintSettingsPane* const pane = dynamic_cast<PaintSettingsPane*>(&root)) {
        return pane;
    }

    for (juce::Component* const child : root.getChildren()) {
        if (PaintSettingsPane* const found = findPaintSettingsPane(*child)) {
            return found;
        }
    }

    return nullptr;
}

TEST_CASE("the brush settings stay open over the canvas only while the paint tool is active", "[editor][paint]")
{
    const std::unique_ptr<SequenceTreeAudioProcessor> processor = makeProcessor(juce::AudioProcessor::wrapperType_Standalone);
    const std::unique_ptr<juce::AudioProcessorEditor> editor(processor->createEditor());

    REQUIRE(editor != nullptr);

    SequenceTreeAudioProcessorEditor& sequenceTreeEditor = static_cast<SequenceTreeAudioProcessorEditor&>(*editor);

    PaintSettingsPane* const pane = findPaintSettingsPane(*editor);

    REQUIRE(pane != nullptr);

    CHECK_FALSE(pane->isVisible());

    sequenceTreeEditor.workspace.nodeCanvas.setActiveTool(NodeCanvas::CanvasTool::Paint);

    CHECK(pane->isVisible());
    CHECK(pane->settings.getParentComponent() == pane);

    CHECK_FALSE(pane->getBounds().isEmpty());

    sequenceTreeEditor.workspace.nodeCanvas.setActiveTool(NodeCanvas::CanvasTool::None);

    CHECK_FALSE(pane->isVisible());
}

TEST_CASE("a brush stroke on the value field is one undo step", "[editor][paint][undo]")
{
    static constexpr int lowPitch = 30;

    const std::unique_ptr<SequenceTreeAudioProcessor> processor = makeProcessor(juce::AudioProcessor::wrapperType_Standalone);
    const std::unique_ptr<juce::AudioProcessorEditor> editor(processor->createEditor());

    REQUIRE(editor != nullptr);

    NodeCanvas& canvas = static_cast<SequenceTreeAudioProcessorEditor&>(*editor).workspace.nodeCanvas;
    GraphState& graph  = processor->document.graphState;

    const juce::Point<int> origin       = visibleWorldOrigin(canvas);
    const juce::Point<int> notePosition = origin + juce::Point<int> { firstColumn, firstRow };

    const int rootId = createRoot(graph, origin.x, origin.y);
    const int nodeId = createChild(graph, rootId, notePosition.x, notePosition.y);

    setNodePitch(graph, nodeId, lowPitch);

    canvas.handleAsyncUpdate();
    canvas.setActiveTool(NodeCanvas::CanvasTool::Paint);

    const ArsNovaUI::CanvasNode* const node = canvas.nodeManager.find(nodeId);

    REQUIRE(node != nullptr);

    const juce::Point<float> nodeOnScreen = node->getNodeCentre().toFloat().transformedBy(canvas.viewTransform);

    canvas.valueField.paintStroke(nodeOnScreen, true);
    canvas.valueField.endStroke();

    const int paintedPitch = graph.getMidiNotes(nodeId).getChild(0).getProperty(ValueTreeIdentifiers::MidiPitch);

    REQUIRE(paintedPitch > lowPitch);

    processor->document.undoManager.undo();

    const int undonePitch = graph.getMidiNotes(nodeId).getChild(0).getProperty(ValueTreeIdentifiers::MidiPitch);

    CHECK(undonePitch == lowPitch);
}

TEST_CASE("panning the canvas during a brush stroke paints each node from its own value and not from what lay at its new place before", "[editor][paint]")
{
    static constexpr int highPitch = 120;
    static constexpr int lowPitch  = 10;
    static constexpr int midPitch  = 64;

    static constexpr float strokeOffset = 150.0f;

    const std::unique_ptr<SequenceTreeAudioProcessor> processor = makeProcessor(juce::AudioProcessor::wrapperType_Standalone);
    const std::unique_ptr<juce::AudioProcessorEditor> editor(processor->createEditor());

    REQUIRE(editor != nullptr);

    NodeCanvas& canvas = static_cast<SequenceTreeAudioProcessorEditor&>(*editor).workspace.nodeCanvas;
    GraphState& graph  = processor->document.graphState;

    const juce::Point<int> origin       = visibleWorldOrigin(canvas);
    const juce::Point<int> highPosition = origin + juce::Point<int> { firstColumn, firstRow };
    const juce::Point<int> lowPosition  = origin + juce::Point<int> { secondColumn, firstRow };

    const int rootId = createRoot(graph, origin.x, origin.y);
    const int highId = createChild(graph, rootId, highPosition.x, highPosition.y);
    const int lowId  = createChild(graph, rootId, lowPosition.x, lowPosition.y);

    setNodePitch(graph, highId, highPitch);
    setNodePitch(graph, lowId, lowPitch);

    canvas.handleAsyncUpdate();
    canvas.setActiveTool(NodeCanvas::CanvasTool::Paint);

    const ArsNovaUI::CanvasNode* const highNode = canvas.nodeManager.find(highId);
    const ArsNovaUI::CanvasNode* const lowNode  = canvas.nodeManager.find(lowId);

    REQUIRE(highNode != nullptr);
    REQUIRE(lowNode != nullptr);

    const juce::Point<float> highOnScreen = highNode->getNodeCentre().toFloat().transformedBy(canvas.viewTransform);
    const juce::Point<float> lowOnScreen  = lowNode->getNodeCentre().toFloat().transformedBy(canvas.viewTransform);
    const juce::Point<float> strokeStart  = highOnScreen + juce::Point<float> { 0.0f, strokeOffset };
    const juce::Point<float> panDistance  = highOnScreen - lowOnScreen;

    REQUIRE(strokeStart.y < static_cast<float>(canvas.getHeight()));

    canvas.valueField.paintStroke(strokeStart, true);

    const juce::AffineTransform pannedView = canvas.viewTransform.translated(panDistance);

    canvas.applyViewTransform(pannedView, canvas.valueField.viewZoom);

    canvas.valueField.paintStroke(highOnScreen, false);
    canvas.valueField.endStroke();

    const int lowNodePitch  = graph.getMidiNotes(lowId).getChild(0).getProperty(ValueTreeIdentifiers::MidiPitch);
    const int highNodePitch = graph.getMidiNotes(highId).getChild(0).getProperty(ValueTreeIdentifiers::MidiPitch);

    CHECK(lowNodePitch < midPitch);
    CHECK(highNodePitch == highPitch);
}
