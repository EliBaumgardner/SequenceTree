import "JuceKit/JuceInterface.h";
import "JuceKit/Catch2.h";
import JuceKit.Core;
import SequenceTree.Core;
import SequenceTree.Editor;
import SequenceTree.EditorTestSupport;
import SequenceTree.Processor;
import SequenceTree.ProcessorTestSupport;
import std;

TEST_CASE("the grid shown while an arrow is dragged by its head is gone when the drag is released", "[gestures][arrows]")
{
    GestureCanvas fixture;

    const juce::ModifierKeys leftButton { juce::ModifierKeys::leftButtonModifier };

    const juce::Point<float> dragDistance { 40.0f, 60.0f };

    const int rootId = fixture.addRoot(100);

    fixture.addChild(rootId, 300);

    fixture.canvas.handleAsyncUpdate();

    REQUIRE_FALSE(fixture.canvas.arrowManager.all().isEmpty());

    const juce::Point<float> head = fixture.canvas.arrowManager.all().getFirst()->getHeadAnchor();

    const juce::MouseEvent press = GestureCanvas::mouseEventOn(fixture.canvas, head, leftButton);
    const juce::MouseEvent moved = press.withNewPosition(head + dragDistance);

    fixture.controller.mouseDown(press);
    fixture.controller.mouseDrag(moved);

    const bool shownWhileDragging = fixture.canvas.gridVisible;

    fixture.controller.mouseUp(moved);

    CHECK(shownWhileDragging);
    CHECK_FALSE(fixture.canvas.gridVisible);
}
