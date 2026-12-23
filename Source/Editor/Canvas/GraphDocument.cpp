module SequenceTree.Editor;

GraphDocument::GraphDocument(GraphState& graphState, juce::UndoManager& undoManager, juce::ValueTree canvasSettings)
    : KitUI::CanvasDocument(graphState.nodeMap, undoManager),
      graphState           (graphState),
      canvasSettings       (canvasSettings),
      nodeFactory          (graphState, &undoManager)
{
}

juce::ValueTree GraphDocument::findNode(int nodeId) const
{
    return graphState.getNode(nodeId);
}

juce::ValueTree GraphDocument::addChildNode(int parentNodeId, juce::Point<int> position, const juce::ModifierKeys& mods)
{
    const bool makeAlternative = mods.isCtrlDown() && mods.isShiftDown();

    const NodeInfo::Position nodePosition { position.x, position.y, KitUI::Theme::nodeRadius };

    const juce::ValueTree child = nodeFactory.create(creationMode, parentNodeId, makeAlternative, nodePosition);

    if (child.isValid()) {
        const ArrowInfo::Settings arrowInfo = ArrowBindingOps::getArrowInfo(canvasSettings);

        nodeFactory.applyArrowInfo(parentNodeId, child.getProperty(KitUI::CanvasIdentifiers::Id), arrowInfo, ArrowInfo::Type::StepIntoTree);
    }

    return child;
}

int GraphDocument::growFrom(int nodeId) const
{
    const juce::ValueTree  nodeTree  = graphState.getNode(nodeId);
    const std::vector<int> memberIds = graphState.encapsulation.memberIds(nodeId);

    if (nodeTree.getType() == ValueTreeIdentifiers::EncapsulatorData && ! memberIds.empty()) {
        return memberIds.back();
    }

    return nodeId;
}

void GraphDocument::addRootNode(juce::Point<int> position)
{
    const NodeInfo::Position nodePosition { position.x, position.y, KitUI::Theme::nodeRadius };

    nodeFactory.createRootNode(nodePosition);
}

static std::unordered_set<int> collectAncestorIds(const GraphState& graphState, int nodeId)
{
    std::unordered_set<int> ancestors;
    std::vector<int>        frontier { nodeId };

    while (! frontier.empty()) {
        const int currentId = frontier.back();

        frontier.pop_back();

        const auto parents = graphState.parentIdsOf.find(currentId);

        if (parents == graphState.parentIdsOf.end()) {
            continue;
        }

        for (const int parentId : parents->second) {
            if (parentId == nodeId) {
                continue;
            }

            if (ancestors.insert(parentId).second) {
                frontier.push_back(parentId);
            }
        }
    }

    return ancestors;
}

void GraphDocument::moveNode(juce::ValueTree nodeTree, juce::Point<int> position)
{
    const int nodeId = nodeTree.getProperty(KitUI::CanvasIdentifiers::Id);

    const NodeInfo::Position oldPosition = graphState.getNodePosition(nodeId);

    const juce::Point<int> offset { position.x - oldPosition.xPosition, position.y - oldPosition.yPosition };

    const std::unordered_set<int> movedIds = collectMovedIds(nodeId);

    graphState.shiftNodes(movedIds, offset, &undoManager);
}

void GraphDocument::removeNode(int nodeId)
{
    graphState.removeNode(nodeId, &undoManager);
}

void GraphDocument::addDanglingArrow(juce::ValueTree nodeTree, juce::Point<int> tipOffset)
{
    const ArrowInfo::Settings arrowInfo = ArrowBindingOps::getArrowInfo(canvasSettings);

    nodeFactory.createDanglingArrow(nodeTree, tipOffset, arrowInfo);
}

void GraphDocument::setDanglingArrowTip(juce::ValueTree arrowTree, juce::Point<int> tipOffset)
{
    nodeFactory.setDanglingArrowTip(arrowTree, tipOffset);
}

void GraphDocument::removeDanglingArrow(juce::ValueTree arrowTree)
{
    nodeFactory.destroyDanglingArrow(arrowTree);
}

void GraphDocument::connect(int parentNodeId, int childNodeId, ConnectionGesture gesture)
{
    const ArrowInfo::Settings arrowInfo = ArrowBindingOps::getArrowInfo(canvasSettings);

    ArrowInfo::Type rootConnectionType = ArrowInfo::Type::StepIntoTree;

    if (gesture == ConnectionGesture::NodeOntoRoot) {
        rootConnectionType = ArrowInfo::Type::CrossRootTree;
    }

    graphState.connectNodes(parentNodeId, childNodeId, &undoManager);

    nodeFactory.applyArrowInfo(parentNodeId, childNodeId, arrowInfo, rootConnectionType);
}

void GraphDocument::disconnect(int startNodeId, int endNodeId)
{
    const auto [ownerNodeId, childNodeId] = graphState.ownershipOf(startNodeId, endNodeId);

    if (graphState.getNode(childNodeId).getType() == ValueTreeIdentifiers::TraversalFlagData) {
        graphState.removeNode(childNodeId, &undoManager);
        return;
    }

    graphState.disconnectNodes(ownerNodeId, childNodeId, &undoManager);
}

bool GraphDocument::canConnect(const KitUI::CanvasNode& startNode, const KitUI::CanvasNode& endNode) const
{
    const bool startsOnModulator = NodeInfo::kindTraits[GraphState::kindOf(startNode.nodeValueTree)].isModulator;

    if (startNode.nodeArrows.count(endNode.nodeId) > 0) {
        return false;
    }

    return ! (startsOnModulator && endNode.nodeValueTree.getType() == ValueTreeIdentifiers::RootNodeData);
}

static std::vector<int> followerIdsOf(const juce::ValueTree& node)
{
    std::vector<int> followerIds;

    juce::Identifier childIdListType = KitUI::CanvasIdentifiers::NodeChildrenIds;

    if (node.getType() == ValueTreeIdentifiers::EncapsulatorData) {
        childIdListType = ValueTreeIdentifiers::EncapsulatedIds;
    }

    for (const juce::ValueTree& child : node.getChildWithName(childIdListType)) {
        followerIds.push_back(child.getProperty(KitUI::CanvasIdentifiers::Id));
    }

    return followerIds;
}

std::unordered_set<int> GraphDocument::collectMovedIds(int draggedNodeId) const
{
    std::unordered_set<int> movedIds;
    std::unordered_set<int> visitedIds = collectAncestorIds(graphState, draggedNodeId);
    std::vector<int>        pendingIds { draggedNodeId };

    visitedIds.insert(draggedNodeId);

    while (! pendingIds.empty()) {
        const int nodeId = pendingIds.back();

        const juce::ValueTree node = graphState.getNode(nodeId);

        const NodeProperties properties(node);

        const int encapsulatorId = properties.encapsulatorId;

        const std::vector<int> groupMemberIds = graphState.encapsulation.memberIds(encapsulatorId);

        pendingIds.pop_back();

        movedIds.insert(nodeId);

        if (! groupMemberIds.empty() && groupMemberIds.front() == nodeId) {
            movedIds.insert(encapsulatorId);
        }

        for (const int followerId : followerIdsOf(node)) {
            if (graphState.getNode(followerId).isValid() && visitedIds.insert(followerId).second) {
                pendingIds.push_back(followerId);
            }
        }
    }

    return movedIds;
}
