module SequenceTree.Editor;

GraphDocument::GraphDocument(GraphState& graphState, juce::UndoManager& undoManager, juce::ValueTree canvasSettings)
    : KitUI::CanvasDocument(graphState.nodeMap, undoManager),
      graphState           (graphState),
      canvasSettings       (canvasSettings),
      nodeFactory          (graphState, JuceKit::Edit::join(undoManager))
{
}

juce::ValueTree GraphDocument::findNode(int nodeId) const
{
    return graphState.nodeIndex.find(nodeId);
}

juce::ValueTree GraphDocument::addChildNode(int parentNodeId, juce::Point<int> position, const juce::ModifierKeys& mods)
{
    const bool makeAlternative = mods.isCtrlDown() && mods.isShiftDown();

    const NodeInfo::Position nodePosition { position.x, position.y, KitUI::Theme::nodeRadius };

    const juce::ValueTree child = nodeFactory.create(creationMode, parentNodeId, makeAlternative, nodePosition);

    if (child.isValid()) {
        const ArrowInfo::Settings arrowInfo = ArrowBindingOps::getArrowInfo(canvasSettings);

        nodeFactory.applyArrowInfo(parentNodeId, JuceKit::CanvasTree::idOf(child), arrowInfo, ArrowInfo::Type::StepIntoTree);
    }

    return child;
}

std::optional<int> GraphDocument::growFrom(int nodeId) const
{
    const juce::ValueTree  nodeTree  = graphState.nodeIndex.find(nodeId);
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

void GraphDocument::moveNode(juce::ValueTree nodeTree, juce::Point<int> position)
{
    const int nodeId = JuceKit::CanvasTree::idOf(nodeTree);

    const juce::Point<int> offset = position - JuceKit::CanvasTree::positionOf(nodeTree);

    const std::unordered_set<int> movedIds = collectMovedIds(nodeId);

    graphState.shiftNodes(movedIds, offset, JuceKit::Edit::join(undoManager));
}

void GraphDocument::removeNode(int nodeId)
{
    graphState.removeNode(nodeId, JuceKit::Edit::join(undoManager));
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

    graphState.connectNodes(parentNodeId, childNodeId, JuceKit::Edit::join(undoManager));

    nodeFactory.applyArrowInfo(parentNodeId, childNodeId, arrowInfo, rootConnectionType);
}

void GraphDocument::disconnect(int startNodeId, int endNodeId)
{
    const auto [ownerNodeId, childNodeId] = graphState.ownershipOf(startNodeId, endNodeId);

    if (graphState.nodeIndex.find(childNodeId).getType() == ValueTreeIdentifiers::TraversalFlagData) {
        graphState.removeNode(childNodeId, JuceKit::Edit::join(undoManager));
        return;
    }

    graphState.disconnectNodes(ownerNodeId, childNodeId, JuceKit::Edit::join(undoManager));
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
    if (node.getType() == ValueTreeIdentifiers::EncapsulatorData) {
        return JuceKit::CanvasTree::idsIn(node.getChildWithName(ValueTreeIdentifiers::EncapsulatedIds));
    }

    return JuceKit::CanvasTree::targetsOf(node);
}

std::unordered_set<int> GraphDocument::collectMovedIds(int draggedNodeId) const
{
    const auto parentIdsOf = [this](int nodeId) {
        const std::span<const int> parentIds = graphState.nodeIndex.parentsOf(nodeId);

        return std::vector<int>(parentIds.begin(), parentIds.end());
    };

    const std::vector<int> ancestorIds = JuceKit::CanvasTree::reach({ draggedNodeId }, parentIdsOf);

    std::unordered_set<int> movedIds;
    std::unordered_set<int> visitedIds(ancestorIds.begin(), ancestorIds.end());
    std::vector<int>        pendingIds { draggedNodeId };

    while (! pendingIds.empty()) {
        const int nodeId = pendingIds.back();

        const juce::ValueTree node = graphState.nodeIndex.find(nodeId);

        const NodeProperties properties(node);

        const int encapsulatorId = properties.encapsulatorId;

        const std::vector<int> groupMemberIds = graphState.encapsulation.memberIds(encapsulatorId);

        pendingIds.pop_back();

        movedIds.insert(nodeId);

        if (! groupMemberIds.empty() && groupMemberIds.front() == nodeId) {
            movedIds.insert(encapsulatorId);
        }

        for (const int followerId : followerIdsOf(node)) {
            if (graphState.nodeIndex.find(followerId).isValid() && visitedIds.insert(followerId).second) {
                pendingIds.push_back(followerId);
            }
        }
    }

    return movedIds;
}
