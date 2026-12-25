import "JuceKit/JuceInterface.h";
import "JuceKit/Catch2.h";
import JuceKit.Core;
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
        return juce::Point<int> { nodeTree.getProperty(JuceKit::CanvasIdentifiers::XPosition), nodeTree.getProperty(JuceKit::CanvasIdentifiers::YPosition) };
    };

    NodeFactory(graph, JuceKit::Edit::untracked).createRootNode({ 0, 0, 25 });

    const juce::ValueTree root       = graph.nodeMap.getChild(graph.nodeMap.getNumChildren() - 1);
    const juce::ValueTree first      = NodeFactory(graph, JuceKit::Edit::untracked).createNode(root.getProperty(JuceKit::CanvasIdentifiers::Id), ValueTreeIdentifiers::NodeData, { 100, 0, 25 });
    const juce::ValueTree second     = NodeFactory(graph, JuceKit::Edit::untracked).createNode(root.getProperty(JuceKit::CanvasIdentifiers::Id), ValueTreeIdentifiers::NodeData, { 100, 100, 25 });
    const juce::ValueTree grandchild = NodeFactory(graph, JuceKit::Edit::untracked).createNode(first.getProperty(JuceKit::CanvasIdentifiers::Id), ValueTreeIdentifiers::NodeData, { 200, 0, 25 });

    const std::vector<int> members { first.getProperty(JuceKit::CanvasIdentifiers::Id), grandchild.getProperty(JuceKit::CanvasIdentifiers::Id) };

    const juce::ValueTree group = NodeFactory(graph, JuceKit::Edit::untracked).createEncapsulator(members);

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

    document.moveNode(graph.nodeIndex.find(firstId), { 150, 40 });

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

    document.addDanglingArrow(graph.nodeIndex.find(rootId), { 100, 0 });
    document.setDanglingArrowTip(graph.nodeIndex.find(rootId).getChildWithName(JuceKit::CanvasIdentifiers::DanglingArrows).getChild(0), { 100, -300 });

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

    NodeFactory(graph, JuceKit::Edit::untracked).createRootNode({ 0, 0, 25 });

    const juce::ValueTree root  = graph.nodeMap.getChild(graph.nodeMap.getNumChildren() - 1);
    const juce::ValueTree child = NodeFactory(graph, JuceKit::Edit::untracked).createNode(root.getProperty(JuceKit::CanvasIdentifiers::Id), ValueTreeIdentifiers::NodeData, { 150, 50, 25 });

    const int childId = child.getProperty(JuceKit::CanvasIdentifiers::Id);

    NodeFactory(graph, JuceKit::Edit::untracked).createDanglingArrow(child, { 100, 0 }, ArrowInfo::Settings {});

    canvas.handleAsyncUpdate();

    REQUIRE(canvas.nodeManager.all().size() == 2);
    REQUIRE(canvas.arrowManager.all().size() == 2);

    CHECK(canvas.nodeManager.find(childId)->getBounds().getCentre() == juce::Point<int> { 150, 50 });

    graph.removeNode(childId, JuceKit::Edit::untracked);

    canvas.handleAsyncUpdate();

    CHECK(canvas.nodeManager.all().size() == 1);
    CHECK(canvas.arrowManager.all().isEmpty());

    graph.nodeMap.removeListener(&canvas.treeListener);

    canvas.clearCanvas();
    canvas.setLookAndFeel(nullptr);
}

TEST_CASE("a new arrow takes the milliseconds and semitones per grid space the canvas settings hold when it is made", "[graph][canvas]")
{
    SequenceTreeAudioProcessor processor;

    GraphDocument document(processor.document.graphState, processor.document.undoManager, processor.document.canvasSettings);

    const juce::Point<int> childPosition { 100, 0 };

    const juce::ModifierKeys noModifiers;

    processor.document.canvasSettings.setProperty(ValueTreeIdentifiers::ArrowXMillisecondsPerSpace, 125, nullptr);
    processor.document.canvasSettings.setProperty(ValueTreeIdentifiers::ArrowYSemitonesPerSpace, 7, nullptr);

    const int rootId = createRoot(processor.document.graphState, 0, 0);

    const juce::ValueTree child    = document.addChildNode(rootId, childPosition, noModifiers);
    const juce::ValueTree children = processor.document.graphState.nodeIndex.find(rootId).getChildWithName(JuceKit::CanvasIdentifiers::NodeChildrenIds);

    REQUIRE(child.isValid());

    const int childId = child.getProperty(JuceKit::CanvasIdentifiers::Id);

    const juce::ValueTree arrow = children.getChildWithProperty(JuceKit::CanvasIdentifiers::Id, childId);

    REQUIRE(arrow.isValid());

    CHECK(static_cast<int>(arrow.getProperty(ValueTreeIdentifiers::ArrowXMillisecondsPerSpace)) == 125);
    CHECK(static_cast<int>(arrow.getProperty(ValueTreeIdentifiers::ArrowYSemitonesPerSpace)) == 7);
}

TEST_CASE("a new arrow takes the bindings the canvas settings hold, even from a parent whose other arrow was made under different bindings", "[graph][canvas]")
{
    SequenceTreeAudioProcessor processor;

    GraphDocument document(processor.document.graphState, processor.document.undoManager, processor.document.canvasSettings);

    const juce::Point<int> firstChildPosition  { 100, 0 };
    const juce::Point<int> secondChildPosition { 200, 0 };

    const juce::ModifierKeys noModifiers;

    const int noBinding       = static_cast<int>(ArrowInfo::Binding::NoBind);
    const int pitchBinding    = static_cast<int>(ArrowInfo::Binding::PitchBind);
    const int durationBinding = static_cast<int>(ArrowInfo::Binding::DurationBind);
    const int rootId          = createRoot(processor.document.graphState, 0, 0);

    processor.document.canvasSettings.setProperty(ValueTreeIdentifiers::ArrowXBinding, durationBinding, nullptr);
    processor.document.canvasSettings.setProperty(ValueTreeIdentifiers::ArrowYBinding, noBinding, nullptr);

    const juce::ValueTree firstChild = document.addChildNode(rootId, firstChildPosition, noModifiers);

    processor.document.canvasSettings.setProperty(ValueTreeIdentifiers::ArrowXBinding, noBinding, nullptr);
    processor.document.canvasSettings.setProperty(ValueTreeIdentifiers::ArrowYBinding, pitchBinding, nullptr);

    const juce::ValueTree secondChild = document.addChildNode(rootId, secondChildPosition, noModifiers);
    const juce::ValueTree children    = processor.document.graphState.nodeIndex.find(rootId).getChildWithName(JuceKit::CanvasIdentifiers::NodeChildrenIds);

    REQUIRE(firstChild.isValid());
    REQUIRE(secondChild.isValid());

    const int firstChildId  = firstChild.getProperty(JuceKit::CanvasIdentifiers::Id);
    const int secondChildId = secondChild.getProperty(JuceKit::CanvasIdentifiers::Id);

    const juce::ValueTree firstArrow  = children.getChildWithProperty(JuceKit::CanvasIdentifiers::Id, firstChildId);
    const juce::ValueTree secondArrow = children.getChildWithProperty(JuceKit::CanvasIdentifiers::Id, secondChildId);

    REQUIRE(firstArrow.isValid());
    REQUIRE(secondArrow.isValid());

    const ArrowInfo::Settings firstSettings  = ArrowBindingOps::getArrowInfo(firstArrow);
    const ArrowInfo::Settings secondSettings = ArrowBindingOps::getArrowInfo(secondArrow);

    CHECK(firstSettings.xBinding  == ArrowInfo::Binding::DurationBind);
    CHECK(firstSettings.yBinding  == ArrowInfo::Binding::NoBind);
    CHECK(secondSettings.xBinding == ArrowInfo::Binding::NoBind);
    CHECK(secondSettings.yBinding == ArrowInfo::Binding::PitchBind);
}
