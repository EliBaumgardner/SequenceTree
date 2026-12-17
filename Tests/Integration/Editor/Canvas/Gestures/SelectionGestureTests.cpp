#include <ArsNovaUI/Canvas/NodeManager.h>
#include <catch2/catch_test_macros.hpp>
#include <juce_gui_basics/juce_gui_basics.h>

#include <algorithm>
#include <cstddef>
#include <unordered_map>
#include <vector>

import SequenceTree.Core;
import SequenceTree.Processor;
import SequenceTree.Editor;
import SequenceTree.EditorTestSupport;

TEST_CASE("deleting the selection removes every selected node in one undo transaction", "[gestures][selection]")
{
    GestureCanvas fixture;

    const int rootId   = fixture.addRoot(100);
    const int firstId  = fixture.addChild(rootId, 200);
    const int secondId = fixture.addChild(firstId, 300);

    fixture.canvas.handleAsyncUpdate();

    fixture.nodeComponent(firstId).setSelectVisual(true);
    fixture.nodeComponent(secondId).setSelectVisual(true);

    fixture.controller.selectionGestures.deleteSelection();

    CHECK(fixture.graph.getNode(rootId).isValid());

    CHECK_FALSE(fixture.graph.getNode(firstId).isValid());
    CHECK_FALSE(fixture.graph.getNode(secondId).isValid());

    fixture.processor.document.undoManager.undo();

    CHECK(fixture.graph.getNode(firstId).isValid());
    CHECK(fixture.graph.getNode(secondId).isValid());
}

TEST_CASE("pasting adds copies of the copied nodes and leaves only the copies selected", "[gestures][selection]")
{
    GestureCanvas fixture;

    const int rootId  = fixture.addRoot(100);
    const int childId = fixture.addChild(rootId, 200);

    fixture.canvas.handleAsyncUpdate();

    fixture.nodeComponent(rootId).setSelectVisual(true);
    fixture.nodeComponent(childId).setSelectVisual(true);

    fixture.controller.selectionGestures.copySelection();
    fixture.controller.selectionGestures.pasteAt({ 300, 300 });

    const std::vector<int> pastedIds = fixture.selectedIds();

    CHECK(fixture.canvas.nodeManager.all().size() == 4);
    CHECK(pastedIds.size() == 2);
    CHECK(std::ranges::find(pastedIds, rootId) == pastedIds.end());
    CHECK(std::ranges::find(pastedIds, childId) == pastedIds.end());
}

TEST_CASE("in arrow mode a shift-drag on the empty canvas draws a selection box and selects the nodes inside it on release", "[gestures][controller]")
{
    GestureCanvas fixture;

    const int rootId   = fixture.addRoot(100);
    const int insideId = fixture.addChild(rootId, 200);

    const juce::ModifierKeys shiftLeftButton(juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::shiftModifier);

    fixture.addChild(rootId, 400);

    fixture.canvas.handleAsyncUpdate();

    fixture.controller.arrowGestures.arrowMode = true;

    fixture.controller.mouseDown(fixture.mouseEventOn(fixture.canvas, { 150.0f, 50.0f }, shiftLeftButton));
    fixture.controller.mouseDrag(fixture.mouseEventOn(fixture.canvas, { 250.0f, 150.0f }, shiftLeftButton));

    CHECK(fixture.canvas.selectionBounds == juce::Rectangle<int> { 150, 50, 100, 100 });

    fixture.controller.mouseUp(fixture.mouseEventOn(fixture.canvas, { 250.0f, 150.0f }, {}));

    CHECK(fixture.selectedIds() == std::vector<int> { insideId });
    CHECK(fixture.canvas.selectionBounds.isEmpty());
}
