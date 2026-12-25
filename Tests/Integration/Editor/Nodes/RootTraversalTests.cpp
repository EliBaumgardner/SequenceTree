import "JuceKit/JuceInterface.h";
import "JuceKit/Catch2.h";
import JuceKit.Core;
import SequenceTree.Core;
import SequenceTree.Editor;
import SequenceTree.EditorTestSupport;
import SequenceTree.Processor;
import std;

TEST_CASE("traversals typed on a root reach the saved document without playing", "[gestures][roots]")
{
    GestureCanvas fixture;

    const int rootId = fixture.addRoot(100);

    fixture.canvas.handleAsyncUpdate();

    RootNode* const rootNode = dynamic_cast<RootNode*>(fixture.canvas.nodeManager.find(rootId));

    REQUIRE(rootNode != nullptr);

    rootNode->rootRectangle.traversalEditor.commitText("4 5b");

    rootNode->rootRectangle.traversalEditor.boundValue.getValueSource().sendChangeMessage(true);

    const juce::ValueTree traversalChildrenIds = fixture.graph.nodeIndex.find(rootId).getChildWithName(ValueTreeIdentifiers::TraversalChildrenIds);

    REQUIRE(traversalChildrenIds.getNumChildren() == 2);

    const TraversalReferenceProperties first (traversalChildrenIds.getChild(0));
    const TraversalReferenceProperties second(traversalChildrenIds.getChild(1));

    CHECK(first.traversalId        == 4);
    CHECK(first.traversalInstance  == 0);
    CHECK(second.traversalId       == 5);
    CHECK(second.traversalInstance == 1);
}

TEST_CASE("undoing traversals typed on a root puts the root's traversals back, and playing keeps them", "[gestures][roots][undo]")
{
    GestureCanvas fixture;

    const int rootId = fixture.addRoot(100);

    fixture.canvas.handleAsyncUpdate();

    RootNode* const rootNode = dynamic_cast<RootNode*>(fixture.canvas.nodeManager.find(rootId));

    REQUIRE(rootNode != nullptr);

    KitUI::ValueEditor& traversalEditor = rootNode->rootRectangle.traversalEditor;

    traversalEditor.commitText("4");

    traversalEditor.boundValue.getValueSource().sendChangeMessage(true);

    traversalEditor.commitText("4 5b");

    traversalEditor.boundValue.getValueSource().sendChangeMessage(true);

    const juce::ValueTree traversalChildrenIds = fixture.graph.nodeIndex.find(rootId).getChildWithName(ValueTreeIdentifiers::TraversalChildrenIds);

    REQUIRE(traversalChildrenIds.getNumChildren() == 2);

    fixture.processor.document.undoManager.undo();

    REQUIRE(traversalChildrenIds.getNumChildren() == 1);

    fixture.canvas.playbackOverlay.setPlaybackActive(true);

    REQUIRE(traversalChildrenIds.getNumChildren() == 1);

    const TraversalReferenceProperties remaining(traversalChildrenIds.getChild(0));

    CHECK(remaining.traversalId       == 4);
    CHECK(remaining.traversalInstance == 0);
}

TEST_CASE("a traversal typed on a flag is created inside the typing's undo step", "[gestures][roots][undo]")
{
    GestureCanvas fixture;

    const int rootId = fixture.addRoot(100);

    const juce::ValueTree flag = NodeFactory(fixture.graph, JuceKit::Edit::untracked).createTraversalFlagNode(rootId, { 200, GestureCanvas::nodeRowY, GestureCanvas::nodeRadius });

    const int flagId = flag.getProperty(JuceKit::CanvasIdentifiers::Id);

    const int typedTraversalId = 7;

    const auto takesTraversal = [](KitUI::ValueEditor& editor) { return editor.getTooltip().startsWith("Type +N"); };

    fixture.canvas.handleAsyncUpdate();

    KitUI::ValueEditor* const flagEditor = KitUI::findComponent<KitUI::ValueEditor>(fixture.nodeComponent(flagId), takesTraversal);

    REQUIRE(flagEditor != nullptr);

    flagEditor->commitText("+" + juce::String(typedTraversalId));

    flagEditor->boundValue.getValueSource().sendChangeMessage(true);

    REQUIRE(fixture.graph.traversals.map.getChildWithProperty(ValueTreeIdentifiers::TraversalId, typedTraversalId).isValid());

    fixture.processor.document.undoManager.undo();

    CHECK_FALSE(fixture.graph.traversals.map.getChildWithProperty(ValueTreeIdentifiers::TraversalId, typedTraversalId).isValid());
}
