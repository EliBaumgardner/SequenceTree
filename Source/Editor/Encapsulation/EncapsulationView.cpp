module SequenceTree.Editor;

EncapsulationView::EncapsulationView(KitUI::EditCanvas& nodeCanvas, GraphState& graphState, const CanvasToolHandler::MouseTargets& mouseTargets)
    : nodeCanvas  (nodeCanvas),
      graphState  (graphState),
      mouseTargets(mouseTargets)
{
}

void EncapsulationView::clearOutlines() const
{
    for (auto& [nodeId, node] : nodeCanvas.nodeManager.all()) {
        if (node != nullptr) {
            Node* const outlinedNode = static_cast<Node*>(node.get());

            outlinedNode->isOutlined = false;

            outlinedNode->repaint();
        }
    }
}

void EncapsulationView::collapse(int encapsulatorId) const
{
    if (! applyCollapsedState(encapsulatorId)) {
        return;
    }

    repositionAll();

    refreshCollapsedArrows();
}

void EncapsulationView::expand(int encapsulatorId) const
{
    auto* const encapsulator = dynamic_cast<Encapsulator*>(nodeCanvas.nodeManager.find(encapsulatorId));

    if (encapsulator == nullptr || encapsulator->memberNodeIds.empty()) {
        return;
    }

    encapsulator->isExpanded = true;

    encapsulator->setVisible(false);
    encapsulator->setInterceptsMouseClicks(false, false);

    showMembers(encapsulator->memberNodeIds);

    refreshMembership(encapsulatorId);
}

void EncapsulationView::refreshMembership(int encapsulatorId) const
{
    auto* const encapsulator = dynamic_cast<Encapsulator*>(nodeCanvas.nodeManager.find(encapsulatorId));

    if (encapsulator == nullptr) {
        return;
    }

    encapsulator->bindToTree();

    if (! encapsulator->isExpanded) {
        return;
    }

    for (const int memberNodeId : encapsulator->memberNodeIds) {
        Node* const member = static_cast<Node*>(nodeCanvas.nodeManager.find(memberNodeId));

        if (member == nullptr) {
            continue;
        }

        member->isEncapsulationRinged   = true;
        member->hasInnerRim             = memberNodeId == encapsulator->memberNodeIds.front();
        member->encapsulationRingColour = encapsulator->nodeColour;

        member->repaint();
    }
}

void EncapsulationView::collapseAll() const
{
    const juce::ValueTree nodeMap = graphState.nodeMap;

    for (int i = 0; i < nodeMap.getNumChildren(); ++i) {
        const juce::ValueTree nodeValueTree = nodeMap.getChild(i);

        if (nodeValueTree.getType() == ValueTreeIdentifiers::EncapsulatorData) {
            applyCollapsedState(JuceKit::CanvasTree::idOf(nodeValueTree));
        }
    }

    repositionAll();

    refreshCollapsedArrows();
}

void EncapsulationView::showMembers(std::span<const int> memberNodeIds) const
{
    for (const int memberNodeId : memberNodeIds) {
        Node* const member = static_cast<Node*>(nodeCanvas.nodeManager.find(memberNodeId));

        if (member == nullptr) {
            continue;
        }

        member->isCollapsed           = false;
        member->isCollapsedExit       = false;
        member->isEncapsulationRinged = false;
        member->hasInnerRim           = false;

        member->setVisible(true);
        member->setInterceptsMouseClicks(mouseTargets.nodes, mouseTargets.nodeParts);

        member->repaint();
    }

    repositionAll();

    refreshCollapsedArrows();
}

void EncapsulationView::syncHighlights() const
{
    for (auto& [nodeId, node] : nodeCanvas.nodeManager.all()) {
        if (auto* const encapsulator = dynamic_cast<Encapsulator*>(node.get())) {
            encapsulator->syncHighlightsFromMembers();
        }
    }
}

void EncapsulationView::recolourGroup(const Encapsulator& encapsulator) const
{
    for (const int memberNodeId : encapsulator.memberNodeIds) {
        Node* const member = static_cast<Node*>(nodeCanvas.nodeManager.find(memberNodeId));

        if (member == nullptr) {
            continue;
        }

        member->encapsulationRingColour = encapsulator.nodeColour;

        member->repaint();
    }
}

juce::Point<int> EncapsulationView::collapsedSpanShift(int nodeId) const
{
    const juce::ValueTree node = graphState.nodeIndex.find(nodeId);

    const NodeProperties properties(node);

    int walkStartId       = nodeId;
    int ownEncapsulatorId = properties.encapsulatorId;

    if (node.getType() == ValueTreeIdentifiers::EncapsulatorData) {
        const std::vector<int> memberNodeIds = graphState.encapsulation.memberIds(nodeId);

        if (memberNodeIds.empty()) {
            return {};
        }

        walkStartId       = memberNodeIds.front();
        ownEncapsulatorId = nodeId;
    }

    juce::Point<int> shift;

    std::unordered_set<int> visited { walkStartId };
    std::unordered_set<int> shiftedEncapsulatorIds;
    std::vector<int>        frontier { walkStartId };

    while (! frontier.empty()) {
        std::vector<int> nextFrontier;

        for (const int currentId : frontier) {
            for (const int parentId : graphState.nodeIndex.parentsOf(currentId)) {
                if (! visited.insert(parentId).second) {
                    continue;
                }

                nextFrontier.push_back(parentId);

                const NodeProperties parent(graphState.nodeIndex.find(parentId));

                const int encapsulatorId = parent.encapsulatorId;

                if (encapsulatorId == NodeInfo::noEncapsulatorId || encapsulatorId == ownEncapsulatorId) {
                    continue;
                }

                const juce::ValueTree encapsulator = graphState.nodeIndex.find(encapsulatorId);

                if (! encapsulator.isValid() || ! shiftedEncapsulatorIds.insert(encapsulatorId).second) {
                    continue;
                }

                auto* const encapsulatorNode =
                    dynamic_cast<Encapsulator*>(nodeCanvas.nodeManager.find(encapsulatorId));

                if (encapsulatorNode != nullptr && encapsulatorNode->isExpanded) {
                    continue;
                }

                const NodeInfo::Position exitPosition         = graphState.getNodePosition(parentId);
                const NodeInfo::Position encapsulatorPosition = graphState.getNodePosition(encapsulatorId);

                shift.x -= exitPosition.xPosition - encapsulatorPosition.xPosition;
                shift.y -= exitPosition.yPosition - encapsulatorPosition.yPosition;
            }
        }

        frontier = std::move(nextFrontier);
    }

    return shift;
}

bool EncapsulationView::applyCollapsedState(int encapsulatorId) const
{
    auto* const encapsulator = dynamic_cast<Encapsulator*>(nodeCanvas.nodeManager.find(encapsulatorId));

    if (encapsulator == nullptr) {
        return false;
    }

    encapsulator->isExpanded = false;
    encapsulator->bindToTree();
    encapsulator->setVisible(true);
    encapsulator->setInterceptsMouseClicks(mouseTargets.nodes, mouseTargets.nodeParts);

    for (const int memberNodeId : encapsulator->memberNodeIds) {
        Node* const member = static_cast<Node*>(nodeCanvas.nodeManager.find(memberNodeId));

        if (member == nullptr) {
            continue;
        }

        member->isCollapsedExit       = memberNodeId == encapsulator->memberNodeIds.back();
        member->isCollapsed           = true;
        member->isOutlined            = false;
        member->isEncapsulationRinged = false;
        member->hasInnerRim           = false;

        member->setVisible(false);
        member->setInterceptsMouseClicks(false, false);
    }

    encapsulator->syncHighlightsFromMembers();
    encapsulator->toFront(false);

    return true;
}

void EncapsulationView::repositionAll() const
{
    for (const auto& [nodeId, node] : nodeCanvas.nodeManager.all()) {
        nodeCanvas.nodeManager.setPosition(nodeId);
    }
}

void EncapsulationView::refreshCollapsedArrows() const
{
    for (KitUI::CanvasArrow* const arrow : nodeCanvas.arrowManager.all()) {
        const Node* const startNode = static_cast<const Node*>(arrow->startNode);
        const Node* const endNode   = static_cast<const Node*>(arrow->endNode);

        if (startNode == nullptr) {
            continue;
        }

        bool isShown = ! startNode->isCollapsed || startNode->isCollapsedExit;

        if (! arrow->isDangling()) {
            isShown = ! (startNode->isCollapsed && endNode->isCollapsed);
        }

        arrow->setVisible(isShown);
    }
}
