import "JuceKit/JuceInterface.h";
import "JuceKit/Catch2.h";
import JuceKit.Core;
import SequenceTree.Core;
import SequenceTree.Editor;
import SequenceTree.EditorTestSupport;
import SequenceTree.Processor;
import std;

TEST_CASE("two span clicks in one tree group the nodes from the first to the second, and a click on the group dissolves it", "[gestures][encapsulation]")
{
    GestureCanvas fixture;

    const int rootId   = fixture.addRoot(100);
    const int firstId  = fixture.addChild(rootId, 200);
    const int middleId = fixture.addChild(firstId, 300);
    const int lastId   = fixture.addChild(middleId, 400);

    const juce::ModifierKeys leftButton(juce::ModifierKeys::leftButtonModifier);

    fixture.canvas.handleAsyncUpdate();

    Node& firstNode = fixture.nodeComponent(firstId);
    Node& lastNode  = fixture.nodeComponent(lastId);

    fixture.canvas.tools.select(CanvasTool::Span);

    fixture.controller.mouseDown(fixture.mouseEventOn(firstNode, {}, leftButton));

    CHECK(firstNode.isOutlined);

    fixture.controller.mouseDown(fixture.mouseEventOn(lastNode, {}, leftButton));

    const int groupId = fixture.graph.nodeIndex.find(firstId).getProperty(ValueTreeIdentifiers::EncapsulatorId, -1);

    REQUIRE(groupId != -1);

    CHECK(fixture.graph.encapsulation.memberIds(groupId) == std::vector<int> { firstId, middleId, lastId });

    fixture.canvas.handleAsyncUpdate();

    Encapsulator& groupNode = fixture.groupComponent(groupId);

    fixture.controller.mouseDown(fixture.mouseEventOn(groupNode, {}, leftButton));

    CHECK_FALSE(fixture.graph.nodeIndex.find(groupId).isValid());

    CHECK(static_cast<int>(fixture.graph.nodeIndex.find(firstId).getProperty(ValueTreeIdentifiers::EncapsulatorId, -1)) == -1);
}

TEST_CASE("a span clicked from the later node to the earlier one still starts its group at the earlier one", "[gestures][encapsulation]")
{
    GestureCanvas fixture;

    const int rootId   = fixture.addRoot(100);
    const int firstId  = fixture.addChild(rootId, 200);
    const int middleId = fixture.addChild(firstId, 300);
    const int lastId   = fixture.addChild(middleId, 400);

    const juce::ModifierKeys leftButton(juce::ModifierKeys::leftButtonModifier);

    fixture.canvas.handleAsyncUpdate();

    Node& firstNode = fixture.nodeComponent(firstId);
    Node& lastNode  = fixture.nodeComponent(lastId);

    fixture.canvas.tools.select(CanvasTool::Span);

    fixture.controller.mouseDown(fixture.mouseEventOn(lastNode, {}, leftButton));
    fixture.controller.mouseDown(fixture.mouseEventOn(firstNode, {}, leftButton));

    const int groupId = fixture.graph.nodeIndex.find(firstId).getProperty(ValueTreeIdentifiers::EncapsulatorId, -1);

    REQUIRE(groupId != -1);

    CHECK(fixture.graph.encapsulation.memberIds(groupId) == std::vector<int> { firstId, middleId, lastId });
}

TEST_CASE("a span click in another tree starts the span again there instead of grouping", "[gestures][encapsulation]")
{
    GestureCanvas fixture;

    const int firstRootId  = fixture.addRoot(100);
    const int firstChildId = fixture.addChild(firstRootId, 200);
    const int otherRootId  = fixture.addRoot(500);
    const int otherChildId = fixture.addChild(otherRootId, 600);
    const int nodeCount    = fixture.graph.nodeMap.getNumChildren();

    const juce::ModifierKeys leftButton(juce::ModifierKeys::leftButtonModifier);

    fixture.canvas.handleAsyncUpdate();

    Node& firstChild = fixture.nodeComponent(firstChildId);
    Node& otherChild = fixture.nodeComponent(otherChildId);

    fixture.canvas.tools.select(CanvasTool::Span);

    fixture.controller.mouseDown(fixture.mouseEventOn(firstChild, {}, leftButton));
    fixture.controller.mouseDown(fixture.mouseEventOn(otherChild, {}, leftButton));

    CHECK_FALSE(firstChild.isOutlined);

    CHECK(otherChild.isOutlined);
    CHECK(fixture.graph.nodeMap.getNumChildren() == nodeCount);
}

TEST_CASE("a span click on a member of an open group is ignored, so a span never takes in a grouped node", "[gestures][encapsulation]")
{
    GestureCanvas fixture;

    const int rootId   = fixture.addRoot(100);
    const int firstId  = fixture.addChild(rootId, 200);
    const int middleId = fixture.addChild(firstId, 300);
    const int lastId   = fixture.addChild(middleId, 400);

    const std::vector<int> memberIds { firstId, middleId };

    const juce::ValueTree group = NodeFactory(fixture.graph, JuceKit::Edit::untracked).createEncapsulator(memberIds);

    const int groupId   = group.getProperty(JuceKit::CanvasIdentifiers::Id);
    const int nodeCount = fixture.graph.nodeMap.getNumChildren();

    const juce::ModifierKeys leftButton(juce::ModifierKeys::leftButtonModifier);

    fixture.canvas.handleAsyncUpdate();

    fixture.canvas.encapsulationView.expand(groupId);

    Node& middleNode = fixture.nodeComponent(middleId);
    Node& lastNode   = fixture.nodeComponent(lastId);

    fixture.canvas.tools.select(CanvasTool::Span);

    fixture.controller.mouseDown(fixture.mouseEventOn(middleNode, {}, leftButton));

    CHECK_FALSE(middleNode.isOutlined);

    fixture.controller.mouseDown(fixture.mouseEventOn(lastNode, {}, leftButton));

    CHECK(lastNode.isOutlined);
    CHECK(fixture.graph.nodeMap.getNumChildren() == nodeCount);
}

TEST_CASE("right-clicking expands a collapsed group, and collapses it from its first or last member only", "[gestures][encapsulation]")
{
    GestureCanvas fixture;

    const int rootId   = fixture.addRoot(100);
    const int firstId  = fixture.addChild(rootId, 200);
    const int middleId = fixture.addChild(firstId, 300);
    const int lastId   = fixture.addChild(middleId, 400);

    const std::vector<int> memberIds { firstId, middleId, lastId };

    const juce::ValueTree group = NodeFactory(fixture.graph, JuceKit::Edit::untracked).createEncapsulator(memberIds);

    const int groupId = group.getProperty(JuceKit::CanvasIdentifiers::Id);

    const juce::ModifierKeys rightButton(juce::ModifierKeys::rightButtonModifier);

    fixture.canvas.handleAsyncUpdate();

    Encapsulator& groupNode = fixture.groupComponent(groupId);

    CHECK_FALSE(groupNode.isExpanded);

    fixture.controller.mouseDown(fixture.mouseEventOn(groupNode, {}, rightButton));

    Node& middleNode = fixture.nodeComponent(middleId);
    Node& lastNode   = fixture.nodeComponent(lastId);

    CHECK(groupNode.isExpanded);

    fixture.controller.mouseDown(fixture.mouseEventOn(middleNode, {}, rightButton));

    CHECK(groupNode.isExpanded);

    fixture.controller.mouseDown(fixture.mouseEventOn(lastNode, {}, rightButton));

    CHECK_FALSE(groupNode.isExpanded);
}

TEST_CASE("a child dragged out of an expanded group's member joins the group after its parent, unless the parent is the last member", "[gestures][encapsulation]")
{
    GestureCanvas fixture;

    const int rootId  = fixture.addRoot(100);
    const int firstId = fixture.addChild(rootId, 200);
    const int lastId  = fixture.addChild(firstId, 300);

    const std::vector<int> memberIds { firstId, lastId };

    const juce::ValueTree group = NodeFactory(fixture.graph, JuceKit::Edit::untracked).createEncapsulator(memberIds);

    const int groupId = group.getProperty(JuceKit::CanvasIdentifiers::Id);

    fixture.canvas.handleAsyncUpdate();

    fixture.canvas.encapsulationView.expand(groupId);

    const int firstChildId = fixture.dragOutChild(firstId);

    fixture.dragOutChild(lastId);

    CHECK(fixture.graph.encapsulation.memberIds(groupId) == std::vector<int> { firstId, firstChildId, lastId });
}

TEST_CASE("leaving the span tool forgets the span start, so the next span click starts a new span", "[gestures][encapsulation]")
{
    GestureCanvas fixture;

    const int rootId    = fixture.addRoot(100);
    const int firstId   = fixture.addChild(rootId, 200);
    const int secondId  = fixture.addChild(firstId, 300);
    const int nodeCount = fixture.graph.nodeMap.getNumChildren();

    const juce::ModifierKeys leftButton(juce::ModifierKeys::leftButtonModifier);

    fixture.canvas.handleAsyncUpdate();

    Node& firstNode  = fixture.nodeComponent(firstId);
    Node& secondNode = fixture.nodeComponent(secondId);

    fixture.canvas.tools.select(CanvasTool::Span);

    fixture.controller.mouseDown(fixture.mouseEventOn(firstNode, {}, leftButton));

    fixture.canvas.tools.select(CanvasTool::None);
    fixture.canvas.tools.select(CanvasTool::Span);

    fixture.controller.mouseDown(fixture.mouseEventOn(secondNode, {}, leftButton));

    CHECK(secondNode.isOutlined);
    CHECK(fixture.graph.nodeMap.getNumChildren() == nodeCount);
}
