import "JuceKit/JuceInterface.h";
import "JuceKit/Catch2.h";
import JuceKit.Core;
import SequenceTree.Core;
import SequenceTree.CoreTestSupport;
import SequenceTree.Editor;
import SequenceTree.EditorTestSupport;
import SequenceTree.Processor;
import SequenceTree.ProcessorTestSupport;
import std;

enum class CanvasEdit { AddChild, AddLengthArrow, MoveNote, CutArrow, RemoveNote, Undo, Redo };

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

TEST_CASE("undoing the removal of a note draws its length arrow again", "[canvas][graph]")
{
    GestureCanvas fixture;

    const int rootId = fixture.addRoot(100);
    const int noteId = fixture.addChild(rootId, 200);

    const juce::Point<int> lengthTip { 100, 0 };

    fixture.document.addDanglingArrow(fixture.graph.nodeIndex.find(noteId), lengthTip);
    fixture.canvas.handleAsyncUpdate();

    const int arrowsBefore = fixture.canvas.arrowManager.all().size();

    fixture.processor.document.undoManager.beginNewTransaction();
    fixture.document.removeNode(noteId);
    fixture.canvas.handleAsyncUpdate();

    const int arrowsWithoutNote = fixture.canvas.arrowManager.all().size();

    fixture.processor.document.undoManager.undo();
    fixture.canvas.handleAsyncUpdate();

    CHECK(arrowsBefore == 2);
    CHECK(arrowsWithoutNote == 0);
    CHECK(fixture.canvas.arrowManager.all().size() == 2);
}

static juce::String drawnOn(const NodeCanvas& canvas)
{
    juce::StringArray lines;

    for (const auto& [nodeId, node] : canvas.nodeManager.all()) {
        const int shown = static_cast<int>(node->isVisible());

        lines.add("node " + juce::String(nodeId) + " at " + node->getBounds().toString() + " shown " + juce::String(shown));
    }

    for (const KitUI::CanvasArrow* arrow : canvas.arrowManager.all()) {
        const int shown = static_cast<int>(arrow->isVisible());

        juce::String end = "tip " + arrow->tipOffset.toString();

        if (arrow->endNode != nullptr) {
            end = "node " + juce::String(arrow->endNode->nodeId);
        }

        lines.add("arrow from " + juce::String(arrow->startNode->nodeId) + " to " + end + " at " + arrow->getBounds().toString() + " shown " + juce::String(shown));
    }

    lines.sort(false);

    return lines.joinIntoString("\n");
}

static juce::String editCanvasAtRandom(GestureCanvas& fixture, juce::Random& random)
{
    static constexpr std::array<CanvasEdit, 12> editMix { CanvasEdit::AddChild, CanvasEdit::AddChild, CanvasEdit::AddChild, CanvasEdit::AddLengthArrow, CanvasEdit::MoveNote, CanvasEdit::MoveNote,
                                                          CanvasEdit::CutArrow, CanvasEdit::CutArrow, CanvasEdit::RemoveNote, CanvasEdit::Undo, CanvasEdit::Undo, CanvasEdit::Redo };

    static constexpr int columnStep = 100;
    static constexpr int rowSpread  = 5;

    GraphState&        graph       = fixture.graph;
    juce::UndoManager& undoManager = fixture.processor.document.undoManager;

    const int editKinds = static_cast<int>(editMix.size());

    const CanvasEdit kind = editMix[static_cast<std::size_t>(random.nextInt(editKinds))];

    const juce::ValueTree picked = graph.nodeMap.getChild(random.nextInt(graph.nodeMap.getNumChildren()));
    const juce::ValueTree parent = graph.getNodeParent(JuceKit::CanvasTree::idOf(picked));

    const int pickedId = JuceKit::CanvasTree::idOf(picked);
    const int parentId = JuceKit::CanvasTree::idOf(parent);

    const int storedX = picked.getProperty(JuceKit::CanvasIdentifiers::XPosition);
    const int storedY = picked.getProperty(JuceKit::CanvasIdentifiers::YPosition);

    const int rowOffset = (random.nextInt(rowSpread) - rowSpread / 2) * columnStep;

    const juce::Point<int> besidePicked { storedX + columnStep, storedY + rowOffset };
    const juce::Point<int> lengthTip    { columnStep, 0 };

    const bool isNote = picked.getType() == ValueTreeIdentifiers::NodeData;
    const bool isRoot = picked.getType() == ValueTreeIdentifiers::RootNodeData;

    const juce::ModifierKeys noModifiers;

    undoManager.beginNewTransaction();

    switch (kind) {
        case CanvasEdit::AddChild:
            if (isNote || isRoot) {
                fixture.document.addChildNode(pickedId, besidePicked, noModifiers);
            }
            break;

        case CanvasEdit::AddLengthArrow:
            if (isNote) {
                fixture.document.addDanglingArrow(picked, lengthTip);
            }
            break;

        case CanvasEdit::MoveNote:
            if (isNote || isRoot) {
                fixture.document.moveNode(picked, besidePicked);
            }
            break;

        case CanvasEdit::CutArrow:
            if (isNote && parent.isValid()) {
                fixture.document.disconnect(parentId, pickedId);
            }
            break;

        case CanvasEdit::RemoveNote:
            if (isNote) {
                fixture.document.removeNode(pickedId);
            }
            break;

        case CanvasEdit::Undo:
            undoManager.undo();
            break;

        case CanvasEdit::Redo:
            undoManager.redo();
            break;
    }

    return "kind " + juce::String(static_cast<int>(kind)) + " on " + juce::String(pickedId);
}

TEST_CASE("after each of a run of edits the canvas shows what a canvas rebuilt from the same patch shows", "[canvas][graph][!shouldfail]")
{
    GestureCanvas fixture;

    juce::Random random(20261226);

    juce::StringArray differingEdits;

    const int editCount = 300;

    const int rootId   = fixture.addRoot(100);
    const int firstId  = fixture.addChild(rootId, 200);
    const int middleId = fixture.addChild(firstId, 300);
    const int lastId   = fixture.addChild(middleId, 400);

    const std::vector<int> memberIds { firstId, middleId };

    fixture.addChild(lastId, 500);

    NodeFactory(fixture.graph, JuceKit::Edit::untracked).createEncapsulator(memberIds);

    fixture.canvas.handleAsyncUpdate();

    for (int edit = 0; edit < editCount; ++edit) {
        const juce::String editName = juce::String(edit) + " " + editCanvasAtRandom(fixture, random);

        fixture.canvas.handleAsyncUpdate();

        const juce::String live = drawnOn(fixture.canvas);

        fixture.canvas.rebuildFromNodeMap(fixture.graph.nodeMap);
        fixture.canvas.handleAsyncUpdate();

        if (drawnOn(fixture.canvas) != live) {
            differingEdits.add(editName);
        }
    }

    CHECK(differingEdits.joinIntoString(", ") == juce::String());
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
