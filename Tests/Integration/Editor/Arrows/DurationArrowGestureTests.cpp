#include <ArsNovaUI/Theme/Visuals.h>
#include <catch2/catch_test_macros.hpp>
#include <juce_audio_processors/juce_audio_processors.h>

#include <cstddef>
#include <memory>

import SequenceTree.Core;
import SequenceTree.Processor;
import SequenceTree.Editor;
import SequenceTree.ProcessorTestSupport;
import SequenceTree.EditorTestSupport;

TEST_CASE("with Control held the duration arrow stays on the first arrow hovered until Control is lifted", "[gestures][duration]")
{
    GestureCanvas fixture;

    const juce::ModifierKeys control(juce::ModifierKeys::ctrlModifier);

    const juce::Point<float> onFirstArrow  { 200.0f, 100.0f };
    const juce::Point<float> onSecondArrow { 600.0f, 100.0f };

    const int firstRootId  = fixture.addRoot(100);
    const int secondRootId = fixture.addRoot(500);

    DurationArrowView& view = fixture.canvas.durationArrowView;

    fixture.addChild(firstRootId, 300);
    fixture.addChild(secondRootId, 700);

    fixture.canvas.handleAsyncUpdate();

    fixture.controller.mouseMove(fixture.mouseEventOn(fixture.canvas, onFirstArrow, control));

    Arrow* const firstArrow = view.arrow.getComponent();

    REQUIRE(firstArrow != nullptr);
    CHECK(firstArrow->startNode == &fixture.nodeComponent(firstRootId));

    fixture.controller.mouseMove(fixture.mouseEventOn(fixture.canvas, onSecondArrow, control));

    CHECK(view.isVisible());
    CHECK(view.arrow.getComponent() == firstArrow);

    fixture.controller.mouseMove(fixture.mouseEventOn(fixture.canvas, onSecondArrow, {}));

    CHECK_FALSE(view.isVisible());

    fixture.controller.mouseMove(fixture.mouseEventOn(fixture.canvas, onSecondArrow, control));

    CHECK(view.isVisible());
    CHECK(view.arrow.getComponent() != firstArrow);
}

TEST_CASE("a Control click off every arrow lets the duration arrow go to the next arrow hovered", "[gestures][duration]")
{
    GestureCanvas fixture;

    const juce::ModifierKeys control(juce::ModifierKeys::ctrlModifier);
    const juce::ModifierKeys controlLeftButton(juce::ModifierKeys::ctrlModifier | juce::ModifierKeys::leftButtonModifier);

    const juce::Point<float> onFirstArrow  { 200.0f, 100.0f };
    const juce::Point<float> onSecondArrow { 600.0f, 100.0f };
    const juce::Point<float> offEveryArrow { 400.0f, 600.0f };

    const int firstRootId  = fixture.addRoot(100);
    const int secondRootId = fixture.addRoot(500);

    DurationArrowView& view = fixture.canvas.durationArrowView;

    fixture.addChild(firstRootId, 300);
    fixture.addChild(secondRootId, 700);

    fixture.canvas.handleAsyncUpdate();

    fixture.controller.mouseMove(fixture.mouseEventOn(fixture.canvas, onFirstArrow, control));

    Arrow* const firstArrow = view.arrow.getComponent();

    REQUIRE(firstArrow != nullptr);

    fixture.controller.mouseDown(fixture.mouseEventOn(fixture.canvas, offEveryArrow, controlLeftButton));
    fixture.controller.mouseUp(fixture.mouseEventOn(fixture.canvas, offEveryArrow, control));

    CHECK_FALSE(view.isVisible());

    fixture.controller.mouseMove(fixture.mouseEventOn(fixture.canvas, onSecondArrow, control));

    CHECK(view.isVisible());
    CHECK(view.arrow.getComponent() != firstArrow);
}

TEST_CASE("the duration arrow starts where its arrow leaves the start node, not inside the node", "[gestures][duration]")
{
    GestureCanvas fixture;

    static constexpr float edgeTolerance = 0.5f;

    const juce::Point<float> canvasOrigin;

    const int rootId = fixture.addRoot(100);

    fixture.addChild(rootId, 300);

    fixture.canvas.handleAsyncUpdate();

    REQUIRE_FALSE(fixture.canvas.arrowManager.all().isEmpty());

    const Arrow& noteArrow = *static_cast<Arrow*>(fixture.canvas.arrowManager.all().getFirst());
    const Node&  rootNode  = fixture.nodeComponent(rootId);

    const juce::Path durationPath = noteArrow.buildDurationPath(ArrowInfo::defaultDurationRatio, canvasOrigin);

    const juce::Point<float> rootCentre    = rootNode.getNodeCentre().toFloat();
    const juce::Point<float> durationStart = durationPath.getPointAlongPath(0.0f);
    const juce::Point<float> direction     = noteArrow.getGeometry(1.0f).direction;

    const float bodyEdge      = rootNode.getBodyExtent(direction);
    const float startDistance = durationStart.getDistanceFrom(rootCentre);

    CHECK(startDistance >= bodyEdge - edgeTolerance);
}

TEST_CASE("lifting Control over a bar, away from the canvas, lets the duration arrow go", "[editor][duration]")
{
    const std::unique_ptr<SequenceTreeAudioProcessor> processor = makeProcessor(juce::AudioProcessor::wrapperType_Standalone);
    const std::unique_ptr<juce::AudioProcessorEditor> editor(processor->createEditor());

    REQUIRE(editor != nullptr);

    SequenceTreeAudioProcessorEditor& sequenceTreeEditor = static_cast<SequenceTreeAudioProcessorEditor&>(*editor);

    NodeCanvas&        canvas = sequenceTreeEditor.workspace.nodeCanvas;
    DurationArrowView& view   = canvas.durationArrowView;
    GraphState&        graph  = processor->document.graphState;

    const juce::Point<int> origin = visibleWorldOrigin(canvas);

    const int rootId = createRoot(graph, origin.x, origin.y);

    createChild(graph, rootId, origin.x + firstColumn, origin.y);

    canvas.handleAsyncUpdate();

    REQUIRE_FALSE(canvas.arrowManager.all().isEmpty());

    Arrow& noteArrow = *static_cast<Arrow*>(canvas.arrowManager.all().getFirst());

    view.showFor(noteArrow);

    sequenceTreeEditor.workspace.bottomBar.modifierKeysChanged(juce::ModifierKeys());

    CHECK_FALSE(view.isVisible());
}
