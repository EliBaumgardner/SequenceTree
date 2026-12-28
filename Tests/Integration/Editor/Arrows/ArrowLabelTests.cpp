import "JuceKit/JuceInterface.h";
import "JuceKit/Catch2.h";
import JuceKit.Core;
import SequenceTree.Core;
import SequenceTree.Editor;
import SequenceTree.EditorTestSupport;
import SequenceTree.Processor;
import SequenceTree.ProcessorTestSupport;
import std;

TEST_CASE("opening an arrow's length label writes nothing to the patch, and a typed length is one step to undo", "[gestures][arrows]")
{
    GestureCanvas fixture;

    constexpr int typedLength = 300;

    const int rootId = fixture.addRoot(100);

    fixture.addChild(rootId, 300);

    fixture.canvas.handleAsyncUpdate();

    REQUIRE_FALSE(fixture.canvas.arrowManager.all().isEmpty());

    Arrow& arrow = *static_cast<Arrow*>(fixture.canvas.arrowManager.all().getFirst());

    const ArrowProperties saved(arrow.arrowTree);

    arrow.beginLabelEdit();

    const int lengthWhileOpen = saved.durationOverride;

    arrow.labelEditor->commitValue();

    const int lengthAfterClosing = saved.durationOverride;

    arrow.beginLabelEdit();

    arrow.labelEditor->textEditor->setText(juce::String(typedLength), juce::dontSendNotification);

    arrow.labelEditor->commitValue();

    const int lengthAfterTyping = saved.durationOverride;

    fixture.processor.document.undoManager.undo();

    CHECK(lengthWhileOpen == ArrowInfo::noDurationOverride);
    CHECK(lengthAfterClosing == ArrowInfo::noDurationOverride);
    CHECK(lengthAfterTyping == typedLength);
    CHECK(saved.durationOverride == ArrowInfo::noDurationOverride);
}
