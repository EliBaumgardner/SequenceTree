import "Libraries/JuceInterface.h";
import "Support/Catch2.h";
import SequenceTree.Core;
import SequenceTree.CoreTestSupport;
import SequenceTree.Editor;
import SequenceTree.Processor;
import SequenceTree.ProcessorTestSupport;
import std;

struct PlainCanvas : public NodeArrowCanvas
{
    using NodeArrowCanvas::NodeArrowCanvas;

    std::unique_ptr<KitUI::CanvasNode> makeNode(const juce::ValueTree&) override
    {
        return std::make_unique<Node>(document.undoManager);
    }
};

TEST_CASE("moving a graph node carries its descendants and the group its first member opens", "[canvas][graph]")
{
    SequenceTreeAudioProcessor processor;

    GraphState& graph = processor.document.graphState;

    GraphDocument document(graph, processor.document.undoManager, processor.document.canvasSettings);

    const auto storedPosition = [](const juce::ValueTree& nodeTree) {
        return juce::Point<int> { nodeTree.getProperty(KitUI::CanvasIdentifiers::XPosition), nodeTree.getProperty(KitUI::CanvasIdentifiers::YPosition) };
    };

    NodeFactory(graph, nullptr).createRootNode({ 0, 0, 25 });

    const juce::ValueTree root       = graph.nodeMap.getChild(graph.nodeMap.getNumChildren() - 1);
    const juce::ValueTree first      = NodeFactory(graph, nullptr).createNode(root.getProperty(KitUI::CanvasIdentifiers::Id), ValueTreeIdentifiers::NodeData, { 100, 0, 25 });
    const juce::ValueTree second     = NodeFactory(graph, nullptr).createNode(root.getProperty(KitUI::CanvasIdentifiers::Id), ValueTreeIdentifiers::NodeData, { 100, 100, 25 });
    const juce::ValueTree grandchild = NodeFactory(graph, nullptr).createNode(first.getProperty(KitUI::CanvasIdentifiers::Id), ValueTreeIdentifiers::NodeData, { 200, 0, 25 });

    const std::vector<int> members { first.getProperty(KitUI::CanvasIdentifiers::Id), grandchild.getProperty(KitUI::CanvasIdentifiers::Id) };

    const juce::ValueTree group = NodeFactory(graph, nullptr).createEncapsulator(members);

    REQUIRE(group.isValid());

    const juce::Point<int> groupBefore = storedPosition(group);

    document.moveNode(root, { 50, 30 });

    CHECK(storedPosition(root)       == juce::Point<int> { 50, 30 });
    CHECK(storedPosition(first)      == juce::Point<int> { 150, 30 });
    CHECK(storedPosition(second)     == juce::Point<int> { 150, 130 });
    CHECK(storedPosition(grandchild) == juce::Point<int> { 250, 30 });
    CHECK(storedPosition(group)      == groupBefore + juce::Point<int> { 50, 30 });

    document.moveNode(grandchild, { 300, 30 });

    CHECK(storedPosition(grandchild) == juce::Point<int> { 300, 30 });
    CHECK(storedPosition(group)      == groupBefore + juce::Point<int> { 50, 30 });
}

TEST_CASE("moving a node clears the typed interval of an arrow only when one of its ends stayed", "[canvas][graph]")
{
    SequenceTreeAudioProcessor processor;

    GraphState& graph = processor.document.graphState;

    GraphDocument document(graph, processor.document.undoManager, processor.document.canvasSettings);

    const int rootId       = createRoot(graph, 0, 0);
    const int firstId      = createChild(graph, rootId, 100, 0);
    const int grandchildId = createChild(graph, firstId, 200, 0);

    juce::ValueTree stretched = graph.getConnection(rootId, firstId);
    juce::ValueTree carried   = graph.getConnection(firstId, grandchildId);

    stretched.setProperty(ValueTreeIdentifiers::ArrowDuration, 333, nullptr);
    carried  .setProperty(ValueTreeIdentifiers::ArrowDuration, 777, nullptr);

    document.moveNode(graph.getNode(firstId), { 150, 40 });

    CHECK_FALSE(ArrowBindingOps::getArrowInfo(stretched).durationOverride.has_value());
    CHECK(ArrowBindingOps::getArrowInfo(carried).durationOverride == 777);
}

TEST_CASE("dragging the tip of a dangling arrow leaves its node's pitch alone", "[canvas][graph]")
{
    SequenceTreeAudioProcessor processor;

    GraphState& graph = processor.document.graphState;

    GraphDocument document(graph, processor.document.undoManager, processor.document.canvasSettings);

    const int rootId = createRoot(graph, 0, 0);

    const juce::ValueTree note = graph.getMidiNotes(rootId).getChildWithName(ValueTreeIdentifiers::MidiNoteData);

    const int startPitch = note.getProperty(ValueTreeIdentifiers::MidiPitch);

    document.addDanglingArrow(graph.getNode(rootId), { 100, 0 });
    document.setDanglingArrowTip(graph.getNode(rootId).getChildWithName(KitUI::CanvasIdentifiers::DanglingArrows).getChild(0), { 100, -300 });

    CHECK(static_cast<int>(note.getProperty(ValueTreeIdentifiers::MidiPitch)) == startPitch);
}

TEST_CASE("an edit canvas builds, places and removes components as its document's tree changes", "[canvas]")
{
    SequenceTreeAudioProcessor processor;

    GraphState& graph = processor.document.graphState;

    GraphDocument document(graph, processor.document.undoManager, processor.document.canvasSettings);

    KitUI::CustomLookAndFeel lookAndFeel;

    PlainCanvas canvas(document);

    canvas.setLookAndFeel(&lookAndFeel);

    graph.nodeMap.addListener(&canvas.treeListener);

    NodeFactory(graph, nullptr).createRootNode({ 0, 0, 25 });

    const juce::ValueTree root  = graph.nodeMap.getChild(graph.nodeMap.getNumChildren() - 1);
    const juce::ValueTree child = NodeFactory(graph, nullptr).createNode(root.getProperty(KitUI::CanvasIdentifiers::Id), ValueTreeIdentifiers::NodeData, { 150, 50, 25 });

    const int childId = child.getProperty(KitUI::CanvasIdentifiers::Id);

    NodeFactory(graph, nullptr).createDanglingArrow(child, { 100, 0 }, ArrowInfo::Settings {});

    canvas.handleAsyncUpdate();

    REQUIRE(canvas.nodeManager.all().size() == 2);
    REQUIRE(canvas.arrowManager.all().size() == 2);

    CHECK(canvas.nodeManager.find(childId)->getBounds().getCentre() == juce::Point<int> { 150, 50 });

    graph.removeNode(childId, nullptr);

    canvas.handleAsyncUpdate();

    CHECK(canvas.nodeManager.all().size() == 1);
    CHECK(canvas.arrowManager.all().isEmpty());

    graph.nodeMap.removeListener(&canvas.treeListener);

    canvas.clearCanvas();
    canvas.setLookAndFeel(nullptr);
}
