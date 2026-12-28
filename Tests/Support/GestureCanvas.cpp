module SequenceTree.EditorTestSupport;

import "JuceKit/JuceInterface.h";
import "JuceKit/Catch2.h";

GestureCanvas::GestureCanvas()
{
    graph.nodeMap.addListener(&canvas.treeListener);

    canvas.setSize(canvasSide, canvasSide);
}

GestureCanvas::~GestureCanvas()
{
    graph.nodeMap.removeListener(&canvas.treeListener);
}

int GestureCanvas::addRoot(int x)
{
    NodeFactory(graph, JuceKit::Edit::untracked).createRootNode({ x, nodeRowY, nodeRadius });

    const int lastIndex = graph.nodeMap.getNumChildren() - 1;

    return graph.nodeMap.getChild(lastIndex).getProperty(JuceKit::CanvasIdentifiers::Id);
}

int GestureCanvas::addChild(int parentId, int x)
{
    const juce::ValueTree child = NodeFactory(graph, JuceKit::Edit::untracked).createNode(parentId, ValueTreeIdentifiers::NodeData, { x, nodeRowY, nodeRadius });

    REQUIRE(child.isValid());

    return child.getProperty(JuceKit::CanvasIdentifiers::Id);
}

int GestureCanvas::dragOutChild(int parentId)
{
    const juce::ModifierKeys shiftLeftButton(juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::shiftModifier);

    const juce::Point<float> dragEnd { 0.0f, dragOutDistance };

    drag(nodeComponent(parentId), dragEnd, shiftLeftButton);

    const int lastIndex = graph.nodeMap.getNumChildren() - 1;

    return graph.nodeMap.getChild(lastIndex).getProperty(JuceKit::CanvasIdentifiers::Id);
}

void GestureCanvas::drag(juce::Component& component, juce::Point<float> dragEnd, juce::ModifierKeys modifiers)
{
    const juce::MouseEvent press = mouseEventOn(component, {}, modifiers);
    const juce::MouseEvent moved = press.withNewPosition(dragEnd);

    controller.mouseDown(press);
    controller.mouseDrag(moved);
    controller.mouseUp(moved);
}

Node& GestureCanvas::nodeComponent(int nodeId)
{
    Node* const node = dynamic_cast<Node*>(canvas.nodeManager.find(nodeId));

    REQUIRE(node != nullptr);

    return *node;
}

Encapsulator& GestureCanvas::groupComponent(int groupId)
{
    Encapsulator* const group = dynamic_cast<Encapsulator*>(canvas.nodeManager.find(groupId));

    REQUIRE(group != nullptr);

    return *group;
}

std::vector<int> GestureCanvas::selectedIds()
{
    std::vector<int> ids;

    for (auto& [nodeId, node] : canvas.nodeManager.all()) {
        if (node->isSelected) {
            ids.push_back(nodeId);
        }
    }

    std::ranges::sort(ids);

    return ids;
}

juce::MouseEvent GestureCanvas::mouseEventOn(juce::Component& component, juce::Point<float> position, juce::ModifierKeys modifiers)
{
    const juce::MouseInputSource source = juce::Desktop::getInstance().getMainMouseSource();

    const juce::Time now = juce::Time::getCurrentTime();

    return juce::MouseEvent(source, position, modifiers, juce::MouseInputSource::defaultPressure, juce::MouseInputSource::defaultOrientation,
                            juce::MouseInputSource::defaultRotation, juce::MouseInputSource::defaultTiltX, juce::MouseInputSource::defaultTiltY,
                            &component, &component, now, position, now, 1, false);
}
