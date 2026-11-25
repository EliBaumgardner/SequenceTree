#include "EncapsulationGestures.h"
#include "Processor/Document/TypedProperties.h"
#include "Editor/Canvas/NodeCanvas.h"
#include "Editor/Nodes/Node.h"
#include "Encapsulator.h"
#include "Processor/Document/Graph/NodeFactory.h"
#include "Processor/Document/Graph/GraphState.h"
#include "Processor/Document/ValueTreeIdentifiers.h"
#include <ArsNovaUI/Canvas/CanvasIdentifiers.h>

EncapsulationGestures::EncapsulationGestures(NodeCanvas& nodeCanvas, GraphState& graphState, juce::UndoManager& undoManager)
    : nodeCanvas (nodeCanvas),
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

    const bool playsNotes = NodeInfo::kindTraits[static_cast<int>(clickedNode->nodeType)].playsNotes;

    if (clickedNode->nodeType == NodeInfo::Kind::Encapsulator) {
        nodeCanvas.clearOutlines();

        spanAnchorNodeId = -1;

        undoManager.beginNewTransaction();

        graphState.encapsulation.dissolve(nodeId, &undoManager);

        return true;
    }

    if (! playsNotes) {
        return true;
    }

    const NodeProperties clicked(clickedNode->nodeValueTree);
    const NodeProperties anchor(graphState.getNode(spanAnchorNodeId));

    const int nodeRootId   = clicked.rootNodeId;
    const int anchorRootId = anchor.rootNodeId;

    if (spanAnchorNodeId < 0 || anchorRootId != nodeRootId) {
        nodeCanvas.clearOutlines();

        spanAnchorNodeId        = nodeId;
        clickedNode->isOutlined = true;

        clickedNode->repaint();

        return true;
    }

    const std::vector<int> spanNodeIds = graphState.nodeIdsBetween(spanAnchorNodeId, nodeId);

    spanAnchorNodeId = -1;

    if (spanNodeIds.empty()) {
        return true;
    }

    nodeCanvas.clearOutlines();

    undoManager.beginNewTransaction();

    NodeFactory(graphState, &undoManager).createEncapsulator(spanNodeIds);

    return true;
}

bool EncapsulationGestures::toggleEncapsulationExpansion(Node& node)
{
    const int nodeId = node.nodeId;

    if (node.nodeType == NodeInfo::Kind::Encapsulator) {
        nodeCanvas.encapsulationView.expand(nodeId);
        return true;
    }

    const NodeProperties properties(node.nodeValueTree);

    const int owningEncapsulatorId = properties.encapsulatorId;

    auto* const owningEncapsulator = dynamic_cast<Encapsulator*>(nodeCanvas.nodeManager.find(owningEncapsulatorId));

    if (owningEncapsulator == nullptr || ! owningEncapsulator->isExpanded || owningEncapsulator->memberNodeIds.empty()) {
        return false;
    }

    const bool isSpanBoundary = nodeId == owningEncapsulator->memberNodeIds.front()
                             || nodeId == owningEncapsulator->memberNodeIds.back();

    if (! isSpanBoundary) {
        return false;
    }

    nodeCanvas.encapsulationView.collapse(owningEncapsulatorId);
    return true;
}

void EncapsulationGestures::switchTool(NodeCanvas& canvas, ToolSwitch toolSwitch)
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

    auto* const owningEncapsulator = dynamic_cast<Encapsulator*>(nodeCanvas.nodeManager.find(owningEncapsulatorId));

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
