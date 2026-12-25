import "JuceKit/JuceInterface.h";
import "JuceKit/Catch2.h";
import JuceKit.Core;
import SequenceTree.Core;
import SequenceTree.Editor;
import SequenceTree.EditorTestSupport;
import SequenceTree.Processor;
import std;

TEST_CASE("the figure canvas shows one chain, grows only from its last node and marks the host", "[canvas][ornament]")
{
    OrnamentLibraries libraries;

    juce::UndoManager undoManager;

    FigureDocument document(libraries, undoManager);

    KitUI::CustomLookAndFeel lookAndFeel;

    juce::ValueTree canvasSettings { ValueTreeIdentifiers::CanvasSettings };

    const auto storedPosition = [](const juce::ValueTree& nodeTree) {
        return juce::Point<int> { nodeTree.getProperty(JuceKit::CanvasIdentifiers::XPosition), nodeTree.getProperty(JuceKit::CanvasIdentifiers::YPosition) };
    };

    document.ornament = libraries.addOrnament({}, JuceKit::Edit::untracked);
    document.nodes    = document.ornament.getChildWithName(ValueTreeIdentifiers::OrnamentFigure);

    OrnamentCanvas canvas(document, canvasSettings);

    canvas.setLookAndFeel(&lookAndFeel);

    document.nodes.addListener(&canvas.treeListener);

    canvas.rebuildFromNodeMap(document.nodes);

    document.addRootNode({ 0, 0 });

    const int firstId = document.nodes.getChild(0).getProperty(JuceKit::CanvasIdentifiers::Id);

    const juce::ValueTree middle = document.addChildNode(firstId, { 100, 0 }, {});

    const int middleId = middle.getProperty(JuceKit::CanvasIdentifiers::Id);

    const juce::ValueTree last = document.addChildNode(middleId, { 200, 0 }, {});

    const int lastId = last.getProperty(JuceKit::CanvasIdentifiers::Id);

    document.addDanglingArrow(last, { 100, 0 });

    canvas.handleAsyncUpdate();

    REQUIRE(canvas.nodeManager.all().size() == 3);
    REQUIRE(canvas.arrowManager.all().size() == 3);

    CHECK(document.growFrom(middleId) == -1);
    CHECK(document.growFrom(lastId)   == lastId);

    CHECK_FALSE(document.addChildNode(middleId, { 150, 50 }, {}).isValid());

    document.moveNode(document.findNode(firstId), { 0, 50 });

    canvas.handleAsyncUpdate();

    CHECK(storedPosition(middle) == juce::Point<int> { 100, 50 });
    CHECK(storedPosition(last)   == juce::Point<int> { 200, 50 });
    CHECK(canvas.nodeManager.find(lastId)->getBounds().getCentre() == juce::Point<int> { 200, 50 });

    OrnamentFigure::toggleHost(document.ornament, middleId, JuceKit::Edit::untracked);

    canvas.refreshHost();

    CHECK(static_cast<Node*>(canvas.nodeManager.find(middleId))->hasInnerRim);

    CHECK_FALSE(static_cast<Node*>(canvas.nodeManager.find(firstId))->hasInnerRim);
    CHECK_FALSE(static_cast<Node*>(canvas.nodeManager.find(lastId))->hasInnerRim);

    document.nodes.removeListener(&canvas.treeListener);

    canvas.clearCanvas();
    canvas.setLookAndFeel(nullptr);
}

TEST_CASE("choosing the host on a note's + button leaves the note's offset as it was", "[canvas][ornament]")
{
    OrnamentLibraries libraries;

    juce::UndoManager undoManager;

    FigureDocument document(libraries, undoManager);

    KitUI::CustomLookAndFeel lookAndFeel;

    juce::ValueTree canvasSettings { ValueTreeIdentifiers::CanvasSettings };

    document.ornament = libraries.addOrnament({}, JuceKit::Edit::untracked);
    document.nodes    = document.ornament.getChildWithName(ValueTreeIdentifiers::OrnamentFigure);

    OrnamentCanvas canvas(document, canvasSettings);

    canvas.setLookAndFeel(&lookAndFeel);

    document.nodes.addListener(&canvas.treeListener);

    canvas.rebuildFromNodeMap(document.nodes);

    document.addRootNode({ 200, 200 });

    canvas.handleAsyncUpdate();

    const juce::ValueTree note = document.nodes.getChild(0);

    const int noteId = note.getProperty(JuceKit::CanvasIdentifiers::Id);

    OrnamentFigureController controller(canvas, document, libraries);

    Node& node = *static_cast<Node*>(canvas.nodeManager.find(noteId));

    node.showIncrementButtons = true;

    node.resized();

    const juce::Point<float> plusButton = node.incrementUpBounds.getCentre().toFloat();

    const juce::MouseEvent press = GestureCanvas::mouseEventOn(node, plusButton, juce::ModifierKeys(juce::ModifierKeys::leftButtonModifier));

    controller.switchClickMode(OrnamentFigureController::ClickMode::PickHost);
    controller.mouseDown(press);
    controller.mouseUp(press);

    const int offset = note.getProperty(ValueTreeIdentifiers::OrnamentOffset);
    const int hostId = document.nodes.getProperty(ValueTreeIdentifiers::OrnamentHostId);

    CHECK(offset == 0);
    CHECK(hostId == noteId);

    document.nodes.removeListener(&canvas.treeListener);

    canvas.clearCanvas();
    canvas.setLookAndFeel(nullptr);
}

TEST_CASE("the grid multiplier spaces a canvas's grid lines and snap points", "[canvas][ornament]")
{
    OrnamentLibraries libraries;

    juce::UndoManager undoManager;

    FigureDocument document(libraries, undoManager);

    juce::ValueTree canvasSettings { ValueTreeIdentifiers::CanvasSettings };

    document.ornament = libraries.addOrnament({}, JuceKit::Edit::untracked);
    document.nodes    = document.ornament.getChildWithName(ValueTreeIdentifiers::OrnamentFigure);

    canvasSettings.setProperty(ValueTreeIdentifiers::OrnamentGridMultiplier, 2.0, nullptr);

    OrnamentCanvas canvas(document, canvasSettings);

    canvas.rebuildFromNodeMap(document.nodes);

    CHECK(canvas.gridSpacing == 100.0f);
    CHECK(canvas.snapPointToGrid({ 148, 102 }) == juce::Point<int> { 148, 100 });

    canvasSettings.setProperty(ValueTreeIdentifiers::OrnamentGridMultiplier, 3.0, nullptr);

    CHECK(canvas.gridSpacing == 150.0f);
    CHECK(canvas.snapPointToGrid({ 148, 102 }) == juce::Point<int> { 150, 102 });
}
