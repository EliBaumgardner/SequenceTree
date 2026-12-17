module;

#include <juce_graphics/juce_graphics.h>

#include <cstddef>
#include <span>
#include <vector>

module SequenceTree.Editor;

import SequenceTree.Core;
import SequenceTree.Interface;
import SequenceTree.Processor;

EncapsulationGestures::EncapsulationGestures(ArsNovaUI::NodeManager& nodeManager, EncapsulationView& view, GraphState& graphState, juce::UndoManager& undoManager)
    : nodeManager(nodeManager),
      view       (view),
      graphState (graphState),
      undoManager(undoManager)
{
    mouseTargets.nodeParts = false;
}

bool EncapsulationGestures::respondToToolMouse(const juce::MouseEvent& event, MouseAction action)
{
    Node* const clickedNode = dynamic_cast<Node*>(event.eventComponent);

    if (action == MouseAction::Up) {
        return false;
    }

    if (action != MouseAction::Down || clickedNode == nullptr) {
        return true;
    }

    const int nodeId = clickedNode->nodeId;

    const bool playsNotes = NodeInfo::kindTraits[clickedNode->nodeType].playsNotes;

    if (clickedNode->nodeType == NodeInfo::Kind::Encapsulator) {
        view.clearOutlines();

        spanAnchorNodeId = -1;

        undoManager.beginNewTransaction();

        graphState.encapsulation.dissolve(nodeId, &undoManager);

        return true;
    }

    if (! playsNotes) {
        return true;
    }

    extendSpan(*clickedNode);

    return true;
}

bool EncapsulationGestures::toggleEncapsulationExpansion(Node& node)
{
    const int nodeId = node.nodeId;

    if (node.nodeType == NodeInfo::Kind::Encapsulator) {
        view.expand(nodeId);
        return true;
    }

    const NodeProperties properties(node.nodeValueTree);

    const int owningEncapsulatorId = properties.encapsulatorId;

    auto* const owningEncapsulator = dynamic_cast<Encapsulator*>(nodeManager.find(owningEncapsulatorId));

    if (owningEncapsulator == nullptr || ! owningEncapsulator->isExpanded || owningEncapsulator->memberNodeIds.empty()) {
        return false;
    }

    const bool isSpanBoundary = nodeId == owningEncapsulator->memberNodeIds.front()
                             || nodeId == owningEncapsulator->memberNodeIds.back();

    if (! isSpanBoundary) {
        return false;
    }

    view.collapse(owningEncapsulatorId);
    return true;
}

void EncapsulationGestures::switchTool(juce::Component& canvas, ToolSwitch toolSwitch)
{
    if (toolSwitch == ToolSwitch::Left) {
        spanAnchorNodeId = -1;

        canvas.setMouseCursor(juce::MouseCursor::NormalCursor);

        return;
    }

    canvas.setMouseCursor(spanCursor());
}

void EncapsulationGestures::adoptCreatedChild(int parentNodeId, const juce::ValueTree& child)
{
    const NodeProperties parent(graphState.getNode(parentNodeId));

    const int owningEncapsulatorId = parent.encapsulatorId;

    auto* const owningEncapsulator = dynamic_cast<Encapsulator*>(nodeManager.find(owningEncapsulatorId));

    if (owningEncapsulator == nullptr || ! owningEncapsulator->isExpanded || owningEncapsulator->memberNodeIds.empty()) {
        return;
    }

    if (parentNodeId == owningEncapsulator->memberNodeIds.back()) {
        return;
    }

    graphState.encapsulation.insertNodeAfter(child.getProperty(ArsNovaUI::CanvasIdentifiers::Id), parentNodeId, &undoManager);
}

juce::MouseCursor EncapsulationGestures::spanCursor() const
{
    const int borderWidth = 1;
    const int hotspot     = spanCursorSize / 2;

    juce::Image cursorImage(juce::Image::ARGB, spanCursorSize, spanCursorSize, true);

    juce::Graphics cursorGraphics(cursorImage);

    cursorGraphics.setColour(juce::Colours::black);
    cursorGraphics.drawRect(cursorImage.getBounds().reduced(borderWidth), borderWidth);

    return juce::MouseCursor(cursorImage, hotspot, hotspot);
}

void EncapsulationGestures::extendSpan(Node& clickedNode)
{
    const int nodeId = clickedNode.nodeId;

    const NodeProperties clicked(clickedNode.nodeValueTree);
    const NodeProperties anchor(graphState.getNode(spanAnchorNodeId));

    const int nodeRootId   = clicked.rootNodeId;
    const int anchorRootId = anchor.rootNodeId;

    const bool isGrouped = ! clicked.encapsulatorId.isUsingDefault();

    if (isGrouped) {
        return;
    }

    if (spanAnchorNodeId < 0 || anchorRootId != nodeRootId) {
        view.clearOutlines();

        spanAnchorNodeId       = nodeId;
        clickedNode.isOutlined = true;

        clickedNode.repaint();

        return;
    }

    const std::vector<int> spanNodeIds = graphState.nodeIdsBetween(spanAnchorNodeId, nodeId);

    spanAnchorNodeId = -1;

    if (spanNodeIds.empty()) {
        return;
    }

    view.clearOutlines();

    undoManager.beginNewTransaction();

    NodeFactory(graphState, &undoManager).createEncapsulator(spanNodeIds);
}
