module;

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <ranges>
#include <utility>
#include <vector>

module SequenceTree.EditorTestSupport;

import SequenceTree.Core;
import SequenceTree.Editor;
import SequenceTree.Interface;
import SequenceTree.Processor;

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
    NodeFactory(graph, nullptr).createRootNode({ x, nodeRowY, nodeRadius });

    const int lastIndex = graph.nodeMap.getNumChildren() - 1;

    return graph.nodeMap.getChild(lastIndex).getProperty(ArsNovaUI::CanvasIdentifiers::Id);
}

int GestureCanvas::addChild(int parentId, int x)
{
    const juce::ValueTree child = NodeFactory(graph, nullptr).createNode(parentId, ValueTreeIdentifiers::NodeData, { x, nodeRowY, nodeRadius });

    REQUIRE(child.isValid());

    return child.getProperty(ArsNovaUI::CanvasIdentifiers::Id);
}

int GestureCanvas::dragOutChild(int parentId)
{
    const juce::ModifierKeys shiftLeftButton(juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::shiftModifier);

    const juce::Point<float> dragEnd { 0.0f, dragOutDistance };

    Node& parentNode = nodeComponent(parentId);

    const juce::MouseEvent press = mouseEventOn(parentNode, {}, shiftLeftButton);
    const juce::MouseEvent drag  = press.withNewPosition(dragEnd);

    controller.mouseDown(press);
    controller.mouseDrag(drag);
    controller.mouseUp(drag);

    const int lastIndex = graph.nodeMap.getNumChildren() - 1;

    return graph.nodeMap.getChild(lastIndex).getProperty(ArsNovaUI::CanvasIdentifiers::Id);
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
