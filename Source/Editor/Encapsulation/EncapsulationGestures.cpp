module SequenceTree.Editor;

EncapsulationGestures::EncapsulationGestures(KitUI::NodeManager& nodeManager, EncapsulationView& view, GraphState& graphState, juce::UndoManager& undoManager)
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

        spanAnchorNodeId.reset();

        const JuceKit::Edit edit = JuceKit::Edit::begin(undoManager);

        graphState.encapsulation.dissolve(nodeId, edit);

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
        view.clearOutlines();

        spanAnchorNodeId.reset();

        canvas.setMouseCursor(juce::MouseCursor::NormalCursor);

        return;
    }

    const juce::MouseCursor spanCursor = KitUI::drawnCursor(spanCursorSize, [](juce::Graphics& graphics, juce::Rectangle<int> area) {
        const int borderWidth = 1;

        graphics.drawRect(area.reduced(borderWidth), borderWidth);
    });

    canvas.setMouseCursor(spanCursor);
}

void EncapsulationGestures::adoptCreatedChild(int parentNodeId, const juce::ValueTree& child)
{
    const NodeProperties parent(graphState.nodeIndex.find(parentNodeId));

    const int owningEncapsulatorId = parent.encapsulatorId;

    auto* const owningEncapsulator = dynamic_cast<Encapsulator*>(nodeManager.find(owningEncapsulatorId));

    if (owningEncapsulator == nullptr || ! owningEncapsulator->isExpanded || owningEncapsulator->memberNodeIds.empty()) {
        return;
    }

    if (parentNodeId == owningEncapsulator->memberNodeIds.back()) {
        return;
    }

    graphState.encapsulation.insertNodeAfter(JuceKit::CanvasTree::idOf(child), parentNodeId, JuceKit::Edit::join(undoManager));
}

void EncapsulationGestures::extendSpan(Node& clickedNode)
{
    const int nodeId = clickedNode.nodeId;

    const NodeProperties clicked(clickedNode.nodeValueTree);

    juce::ValueTree anchorTree;

    if (spanAnchorNodeId.has_value()) {
        anchorTree = graphState.nodeIndex.find(*spanAnchorNodeId);
    }

    const NodeProperties anchor(anchorTree);

    const int nodeRootId   = clicked.rootNodeId;
    const int anchorRootId = anchor.rootNodeId;

    const bool isGrouped = ! clicked.encapsulatorId.isUsingDefault();

    if (isGrouped) {
        return;
    }

    if (! spanAnchorNodeId.has_value() || anchorRootId != nodeRootId) {
        view.clearOutlines();

        spanAnchorNodeId       = nodeId;
        clickedNode.isOutlined = true;

        clickedNode.repaint();

        return;
    }

    const std::vector<int> spanNodeIds = graphState.nodeIdsBetween(*spanAnchorNodeId, nodeId);

    spanAnchorNodeId.reset();

    if (spanNodeIds.empty()) {
        return;
    }

    view.clearOutlines();

    const JuceKit::Edit edit = JuceKit::Edit::begin(undoManager);

    NodeFactory(graphState, edit).createEncapsulator(spanNodeIds);
}
