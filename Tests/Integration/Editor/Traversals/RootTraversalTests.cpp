#include <ArsNovaUI/Canvas/NodeManager.h>
#include <ArsNovaUI/Editors/ValueEditor.h>
#include <catch2/catch_test_macros.hpp>
#include <juce_gui_basics/juce_gui_basics.h>

import SequenceTree.Core;
import SequenceTree.Editor;
import SequenceTree.EditorTestSupport;
import SequenceTree.Processor;
import SequenceTree.Standard;

TEST_CASE("traversals typed on a root reach the saved document without playing", "[gestures][roots]")
{
    GestureCanvas fixture;

    const int rootId = fixture.addRoot(100);

    fixture.canvas.handleAsyncUpdate();

    RootNode* const rootNode = dynamic_cast<RootNode*>(fixture.canvas.nodeManager.find(rootId));

    REQUIRE(rootNode != nullptr);

    rootNode->rootRectangle.traversalEditor.commitText("4 5b");

    rootNode->rootRectangle.traversalEditor.boundValue.getValueSource().sendChangeMessage(true);

    const juce::ValueTree traversalChildrenIds = fixture.graph.getNode(rootId).getChildWithName(ValueTreeIdentifiers::TraversalChildrenIds);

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

    ArsNovaUI::ValueEditor& traversalEditor = rootNode->rootRectangle.traversalEditor;

    traversalEditor.commitText("4");

    traversalEditor.boundValue.getValueSource().sendChangeMessage(true);

    traversalEditor.commitText("4 5b");

    traversalEditor.boundValue.getValueSource().sendChangeMessage(true);

    const juce::ValueTree traversalChildrenIds = fixture.graph.getNode(rootId).getChildWithName(ValueTreeIdentifiers::TraversalChildrenIds);

    REQUIRE(traversalChildrenIds.getNumChildren() == 2);

    fixture.processor.document.undoManager.undo();

    REQUIRE(traversalChildrenIds.getNumChildren() == 1);

    fixture.canvas.setPlaybackActive(true);

    REQUIRE(traversalChildrenIds.getNumChildren() == 1);

    const TraversalReferenceProperties remaining(traversalChildrenIds.getChild(0));

    CHECK(remaining.traversalId       == 4);
    CHECK(remaining.traversalInstance == 0);
}
