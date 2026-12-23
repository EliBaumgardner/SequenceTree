module SequenceTree.Processor;

import "Libraries/JuceProcessor.h";

GraphState::GraphState()
{
    nodeMap = juce::ValueTree(ValueTreeIdentifiers::NodeMap);

    nodeMap.addListener(this);
}

GraphState::~GraphState()
{
    nodeMap.removeListener(this);
}

juce::ValueTree GraphState::addRootNode(juce::UndoManager* undoManager)
{
    const int rootId = allocateNodeId();

    juce::ValueTree rootNode             {ValueTreeIdentifiers::RootNodeData};
    juce::ValueTree nodeChildrenIds      {KitUI::CanvasIdentifiers::NodeChildrenIds};
    juce::ValueTree midiNotesData        {ValueTreeIdentifiers::MidiNotesData};
    juce::ValueTree traversalChildrenIds {ValueTreeIdentifiers::TraversalChildrenIds};

    NodeProperties properties(rootNode);

    rootNode.addChild(midiNotesData,        -1, undoManager);
    rootNode.addChild(nodeChildrenIds,      -1, undoManager);
    rootNode.addChild(traversalChildrenIds, -1, undoManager);

    setNodeLimitProperties(rootNode, undoManager);

    properties.loopLimit .setValue(NodePropertyTable::defaultRootLoopLimit, undoManager);
    properties.rootNodeId.setValue(rootId,               undoManager);

    rootNode.setProperty(KitUI::CanvasIdentifiers::Id, rootId, undoManager);

    nodeMap.addChild(rootNode, -1, undoManager);

    return rootNode;
}

juce::ValueTree GraphState::addChildNode(int parentNodeId, const juce::Identifier& nodeType,
                                         juce::UndoManager* undoManager)
{
    juce::ValueTree parentNode = getNode(parentNodeId);

    if (!parentNode.isValid() || !parentNode.getChildWithName(KitUI::CanvasIdentifiers::NodeChildrenIds).isValid()) {
        return {};
    }

    const NodeProperties parentProperties(parentNode);

    const int rootId    = parentProperties.rootNodeId;
    const int newNodeId = allocateNodeId();

    juce::ValueTree node            {nodeType};
    juce::ValueTree nodeChildrenIds {KitUI::CanvasIdentifiers::NodeChildrenIds};
    juce::ValueTree midiNotesData   {ValueTreeIdentifiers::MidiNotesData};

    NodeProperties properties(node);

    node.addChild(nodeChildrenIds, -1, undoManager);
    node.addChild(midiNotesData,   -1, undoManager);

    setNodeLimitProperties(node, undoManager);

    properties.rootNodeId.setValue(rootId, undoManager);

    node.setProperty(KitUI::CanvasIdentifiers::Id, newNodeId, undoManager);

    if (! parentProperties.nodeColour.isUsingDefault()) {
        properties.nodeColour.setValue(parentProperties.nodeColour, undoManager);
    }

    connectNodes(parentNodeId, newNodeId, undoManager);

    nodeMap.addChild(node, -1, undoManager);

    return node;
}

juce::ValueTree GraphState::addTraversalFlagNode(int parentNodeId, juce::UndoManager* undoManager)
{
    [[maybe_unused]] const NodeInfo::Kind parentKind = kindOf(getNode(parentNodeId));

    jassert(NodeInfo::kindTraits[parentKind].playsNotes || parentKind == NodeInfo::Kind::TraversalFlag);

    juce::ValueTree node = addChildNode(parentNodeId, ValueTreeIdentifiers::TraversalFlagData, undoManager);

    juce::ValueTree traversalChildrenIds {ValueTreeIdentifiers::TraversalChildrenIds};

    NodeProperties properties(node);

    node.addChild(traversalChildrenIds, -1, undoManager);

    properties.traversalFlagValue.setValue(0, undoManager);

    return node;
}

juce::ValueTree GraphState::addModulator(int parentNodeId, NodeInfo::Kind kind, juce::UndoManager* undoManager)
{
    juce::ValueTree parentNode = getNode(parentNodeId);

    [[maybe_unused]] const NodeInfo::KindTraits& parentTraits  = NodeInfo::kindTraits[kindOf(parentNode)];
    [[maybe_unused]] const NodeInfo::KindTraits& newNodeTraits = NodeInfo::kindTraits[kind];

    [[maybe_unused]] const bool parentFitsKind = (kind == NodeInfo::Kind::ModulatorRoot && parentTraits.playsNotes)
                                              || (kind != NodeInfo::Kind::ModulatorRoot && parentTraits.isModulator);

    jassert(parentNode.isValid());
    jassert(newNodeTraits.isModulator);
    jassert(parentFitsKind);

    const int newNodeId = allocateNodeId();

    juce::ValueTree modulatorNode = addModulatorNode(parentNode, kind, newNodeId, undoManager);

    nodeMap.addChild(modulatorNode, -1, undoManager);

    return modulatorNode;
}

juce::ValueTree GraphState::getNode(int nodeId) const
{
    const auto indexed = nodeIndex.find(nodeId);

    if (indexed == nodeIndex.end()) {
        return {};
    }

    return indexed->second;
}

juce::ValueTree GraphState::getNodeParent(int nodeId) const
{
    std::vector<int>        frontier {nodeId};
    std::unordered_set<int> visited  {nodeId};

    while (! frontier.empty()) {
        const int currentId = frontier.front();
        frontier.erase(frontier.begin());

        const auto parents = parentIdsOf.find(currentId);

        if (parents == parentIdsOf.end()) {
            continue;
        }

        for (const int parentId : parents->second) {
            const juce::ValueTree parent = getNode(parentId);

            if (! parent.isValid()) {
                continue;
            }

            if (parent.getType() != ValueTreeIdentifiers::TraversalFlagData) {
                return parent;
            }

            if (visited.insert(parentId).second) {
                frontier.push_back(parentId);
            }
        }
    }

    return {};
}

juce::ValueTree GraphState::getMidiNotes(int nodeId) const
{
    juce::ValueTree node      = getNode(nodeId);
    juce::ValueTree midiNotes = node.getChildWithName(ValueTreeIdentifiers::MidiNotesData);

    if (! node.isValid() || ! midiNotes.isValid()) {
        return {};
    }

    return midiNotes;
}

juce::ValueTree GraphState::getConnection(int parentNodeId, int childNodeId) const
{
    juce::ValueTree nodeChildrenIds = getNode(parentNodeId).getChildWithName(KitUI::CanvasIdentifiers::NodeChildrenIds);

    return nodeChildrenIds.getChildWithProperty(KitUI::CanvasIdentifiers::Id, childNodeId);
}

GraphState::ArrowOwnership GraphState::ownershipOf(int startNodeId, int endNodeId) const
{
    const juce::ValueTree startChildren = getNode(startNodeId).getChildWithName(KitUI::CanvasIdentifiers::NodeChildrenIds);

    if (startChildren.getChildWithProperty(KitUI::CanvasIdentifiers::Id, endNodeId).isValid()) {
        return { startNodeId, endNodeId };
    }

    return { endNodeId, startNodeId };
}

void GraphState::connectNodes(int parentNodeId, int childNodeId, juce::UndoManager* undoManager)
{
    juce::ValueTree parentNode = getNode(parentNodeId);
    juce::ValueTree childNode  = getNode(childNodeId);

    if (!parentNode.isValid() || parentNodeId == childNodeId || getConnection(parentNodeId, childNodeId).isValid()) {
        return;
    }

    const NodeInfo::Kind parentKind = kindOf(parentNode);

    juce::ValueTree childId {ValueTreeIdentifiers::NodeId};
    childId.setProperty(KitUI::CanvasIdentifiers::Id, childNodeId, undoManager);

    ArrowInfo::Settings arrowInfo;

    if (NodeInfo::kindTraits[parentKind].isAlternative) {
        arrowInfo.xBinding = ArrowInfo::Binding::NoBind;
        arrowInfo.yBinding = ArrowInfo::Binding::DurationBind;
    }

    ArrowBindingOps::setArrowInfo(childId, arrowInfo, undoManager);

    parentNode.getChildWithName(KitUI::CanvasIdentifiers::NodeChildrenIds).addChild(childId, -1, undoManager);

    if (! childNode.isValid()) {
        return;
    }

    const NodeProperties parentProperties(parentNode);

    NodeProperties childProperties(childNode);

    if (! parentProperties.nodeColour.isUsingDefault()) {
        childProperties.nodeColour.setValue(parentProperties.nodeColour, undoManager);
    }
    else {
        childProperties.nodeColour.resetToDefault(undoManager);
    }
}

void GraphState::disconnectNodes(int parentNodeId, int childNodeId, juce::UndoManager* undoManager)
{
    juce::ValueTree parentNode = getNode(parentNodeId);

    juce::ValueTree nodeChildrenIds = parentNode.getChildWithName(KitUI::CanvasIdentifiers::NodeChildrenIds);

    if (! nodeChildrenIds.isValid()) {
        return;
    }

    juce::ValueTree childId = nodeChildrenIds.getChildWithProperty(KitUI::CanvasIdentifiers::Id, childNodeId);

    if (childId.isValid()) {
        nodeChildrenIds.removeChild(childId, undoManager);
    }
}

void GraphState::removeNode(int nodeId, juce::UndoManager* undoManager)
{
    juce::ValueTree node = getNode(nodeId);
    jassert(node.isValid());

    if (node.getType() == ValueTreeIdentifiers::EncapsulatorData) {
        encapsulation.removeGroup(nodeId, undoManager);
        return;
    }

    std::vector<int> parentIds;

    const auto parents = parentIdsOf.find(nodeId);

    if (parents != parentIdsOf.end()) {
        parentIds = parents->second;
    }

    const NodeProperties properties(node);

    const int encapsulatorId = properties.encapsulatorId;

    nodeMap.removeChild(node, undoManager);

    for (const int parentId : parentIds) {
        disconnectNodes(parentId, nodeId, undoManager);
    }

    encapsulation.removeMember(nodeId, encapsulatorId, undoManager);
}

void GraphState::addMidiNote(int nodeId, NodeInfo::Note note, juce::UndoManager* undoManager)
{
    juce::ValueTree node = getNode(nodeId);

    jassert(node.isValid());
    jassert(NodeInfo::kindTraits[kindOf(node)].playsNotes);

    juce::ValueTree midiNote {ValueTreeIdentifiers::MidiNoteData};

    NoteProperties properties(midiNote);

    properties.midiPitch   .setValue(note.pitch,       undoManager);
    properties.midiVelocity.setValue(note.velocity,    undoManager);
    properties.midiDuration.setValue(note.duration,    undoManager);
    properties.midiChannel .setValue(note.midiChannel, undoManager);

    node.getChildWithName(ValueTreeIdentifiers::MidiNotesData).addChild(midiNote, -1, undoManager);
}

void GraphState::setNodeColour(int nodeId, const juce::String& colourText, juce::UndoManager* undoManager)
{
    juce::ValueTree node = getNode(nodeId);

    NodeProperties properties(node);

    const int encapsulatorId = properties.encapsulatorId;

    std::vector<int> pendingIds { nodeId };

    std::unordered_set<int> visitedIds { nodeId };

    jassert(node.isValid());

    properties.nodeColour.setValue(colourText, undoManager);

    if (node.getType() == ValueTreeIdentifiers::EncapsulatorData) {
        const std::vector<int> memberNodeIds = encapsulation.memberIds(nodeId);

        if (! memberNodeIds.empty()) {
            NodeProperties firstMember(getNode(memberNodeIds.front()));

            firstMember.nodeColour.setValue(colourText, undoManager);
        }

        return;
    }

    while (! pendingIds.empty()) {
        const juce::ValueTree childIds = getNode(pendingIds.back()).getChildWithName(KitUI::CanvasIdentifiers::NodeChildrenIds);

        pendingIds.pop_back();

        for (int childIndex = 0; childIndex < childIds.getNumChildren(); ++childIndex) {
            const int       childId = childIds.getChild(childIndex).getProperty(KitUI::CanvasIdentifiers::Id);
            juce::ValueTree child   = getNode(childId);

            NodeProperties childProperties(child);

            const int childEncapsulatorId = childProperties.encapsulatorId;

            if (! child.isValid() || ! visitedIds.insert(childId).second) {
                continue;
            }

            if (encapsulatorId >= 0 && childEncapsulatorId != encapsulatorId) {
                continue;
            }

            childProperties.nodeColour.setValue(colourText, undoManager);

            pendingIds.push_back(childId);
        }
    }
}

void GraphState::setNodePosition(juce::ValueTree node, NodeInfo::Position nodePosition, juce::UndoManager* undoManager)
{
    NodeProperties properties(node);

    jassert(node.isValid());

    node.setProperty(KitUI::CanvasIdentifiers::XPosition, nodePosition.xPosition, undoManager);
    node.setProperty(KitUI::CanvasIdentifiers::YPosition, nodePosition.yPosition, undoManager);

    properties.radius.setValue(nodePosition.radius, undoManager);

    const int nodeId = node.getProperty(KitUI::CanvasIdentifiers::Id);

    arrows.clearArrowDurations(nodeId, { nodeId }, undoManager);

    arrows.syncPitchBindings(nodeId, undoManager);
}

void GraphState::shiftNodes(const std::unordered_set<int>& nodeIds, juce::Point<int> offset, juce::UndoManager* undoManager)
{
    for (const int nodeId : nodeIds) {
        juce::ValueTree node = getNode(nodeId);

        const NodeInfo::Position position = getNodePosition(nodeId);

        const int shiftedX = position.xPosition + offset.x;
        const int shiftedY = position.yPosition + offset.y;

        node.setProperty(KitUI::CanvasIdentifiers::XPosition, shiftedX, undoManager);
        node.setProperty(KitUI::CanvasIdentifiers::YPosition, shiftedY, undoManager);
    }

    for (const int nodeId : nodeIds) {
        arrows.clearArrowDurations(nodeId, nodeIds, undoManager);

        arrows.syncPitchBindings(nodeId, undoManager);
    }
}

void GraphState::replaceState(const juce::ValueTree& restoredNodeMap,
                              const juce::ValueTree& restoredTraversalMap)
{
    traversals.map.removeAllChildren(nullptr);
    nodeMap.removeAllChildren(nullptr);

    for (int i = 0; i < restoredTraversalMap.getNumChildren(); ++i) {
        juce::ValueTree restored = restoredTraversalMap.getChild(i).createCopy();

        const TraversalProperties properties(restored);

        if (properties.channel.isUsingDefault()) {
            restored.setProperty(ValueTreeIdentifiers::TraversalChannel, TraversalState::defaultChannel, nullptr);
        }

        if (properties.transpose.isUsingDefault()) {
            restored.setProperty(ValueTreeIdentifiers::TraversalTranspose, TraversalState::defaultTranspose, nullptr);
        }

        if (properties.velocity.isUsingDefault()) {
            restored.setProperty(ValueTreeIdentifiers::TraversalVelocity, TraversalState::defaultVelocity, nullptr);
        }

        traversals.map.addChild(restored, -1, nullptr);
    }

    for (int i = 0; i < restoredNodeMap.getNumChildren(); ++i) {
        nodeMap.addChild(restoredNodeMap.getChild(i).createCopy(), -1, nullptr);
    }

    nodeIdIncrement = 0;

    for (int i = 0; i < nodeMap.getNumChildren(); ++i) {
        const int id = nodeMap.getChild(i).getProperty(KitUI::CanvasIdentifiers::Id);

        if (id > nodeIdIncrement) {
            nodeIdIncrement = id;
        }
    }
}

NodeInfo::Position GraphState::getNodePosition(int nodeId) const
{
    juce::ValueTree node = getNode(nodeId);

    const NodeProperties properties(node);

    NodeInfo::Position nodePosition;

    jassert(node.isValid());

    nodePosition.xPosition = node.getProperty(KitUI::CanvasIdentifiers::XPosition);
    nodePosition.yPosition = node.getProperty(KitUI::CanvasIdentifiers::YPosition);
    nodePosition.radius    = properties.radius;

    return nodePosition;
}

bool GraphState::connectsToOtherTreeRoot(int parentNodeId, int childNodeId) const
{
    const juce::ValueTree childTree  = getNode(childNodeId);
    const juce::ValueTree parentTree = getNode(parentNodeId);

    if (childTree.getType() != ValueTreeIdentifiers::RootNodeData) {
        return false;
    }

    if (NodeInfo::kindTraits[kindOf(parentTree)].isModulator) {
        return false;
    }

    const NodeProperties parentProperties(parentTree);

    return parentProperties.rootNodeId != childNodeId;
}

int GraphState::allocateNodeId()
{
    do {
        if (nodeIdIncrement >= highestNodeId) {
            nodeIdIncrement = lowestNodeId - 1;
        }

        ++nodeIdIncrement;
    } while (nodeIndex.contains(nodeIdIncrement));

    return nodeIdIncrement;
}

std::vector<int> GraphState::nodeIdsBetween(int startNodeId, int endNodeId) const
{
    std::unordered_map<int, int> previousNodeId = searchParentLinks(startNodeId, endNodeId);

    std::vector<int> spanNodeIds;

    int stepsTowardsRoot = 0;

    if (previousNodeId.count(endNodeId) == 0) {
        return spanNodeIds;
    }

    for (int nodeId = endNodeId; nodeId != startNodeId; nodeId = previousNodeId.at(nodeId)) {
        const auto parents = parentIdsOf.find(previousNodeId.at(nodeId));

        if (parents != parentIdsOf.end() && std::ranges::contains(parents->second, nodeId)) {
            ++stepsTowardsRoot;
        }

        spanNodeIds.push_back(nodeId);
    }

    spanNodeIds.push_back(startNodeId);

    const int stepsAwayFromRoot = static_cast<int>(spanNodeIds.size()) - 1 - stepsTowardsRoot;

    const bool endIsEarlier = stepsTowardsRoot > stepsAwayFromRoot || (stepsTowardsRoot == stepsAwayFromRoot && endNodeId < startNodeId);

    if (! endIsEarlier) {
        std::ranges::reverse(spanNodeIds);
    }

    collectDescendants(spanNodeIds);

    return spanNodeIds;
}

NodeInfo::Kind GraphState::kindOf(const juce::ValueTree& node)
{
    const juce::Identifier type = node.getType();

    if (type == ValueTreeIdentifiers::RootNodeData) {
        return NodeInfo::Kind::Root;
    }

    if (type == ValueTreeIdentifiers::AlternativeNodeData) {
        return NodeInfo::Kind::Alternative;
    }

    if (type == ValueTreeIdentifiers::ModulatorRootData) {
        return NodeInfo::Kind::ModulatorRoot;
    }

    if (type == ValueTreeIdentifiers::ModulatorData) {
        return NodeInfo::Kind::Modulator;
    }

    if (type == ValueTreeIdentifiers::AlternativeModulatorData) {
        return NodeInfo::Kind::AlternativeModulator;
    }

    if (type == ValueTreeIdentifiers::TraversalFlagData) {
        return NodeInfo::Kind::TraversalFlag;
    }

    if (type == ValueTreeIdentifiers::EncapsulatorData) {
        return NodeInfo::Kind::Encapsulator;
    }

    return NodeInfo::Kind::Node;
}

static bool containsItself(const std::unordered_map<int, std::vector<int>>& groupMembers, int groupId)
{
    std::unordered_set<int> visitedIds;

    std::vector<int> pendingIds = groupMembers.at(groupId);

    while (! pendingIds.empty()) {
        const int memberId = pendingIds.back();

        pendingIds.pop_back();

        if (memberId == groupId) {
            return true;
        }

        const auto members = groupMembers.find(memberId);

        if (members != groupMembers.end() && visitedIds.insert(memberId).second) {
            pendingIds.insert(pendingIds.end(), members->second.begin(), members->second.end());
        }
    }

    return false;
}

static juce::String findNodeProblem(const juce::ValueTree& node)
{
    std::unordered_set<int> targets;

    const int nodeId = node.getProperty(KitUI::CanvasIdentifiers::Id);

    const bool isUnknownType = GraphState::kindOf(node) == NodeInfo::Kind::Node && node.getType() != ValueTreeIdentifiers::NodeData;

    if (isUnknownType) {
        return "A node has the unknown type " + node.getType().toString() + ".";
    }

    if (nodeId < GraphState::lowestNodeId || nodeId > GraphState::highestNodeId) {
        return "A node has the id " + juce::String(nodeId) + ", but node ids run from " + juce::String(GraphState::lowestNodeId)
             + " to " + juce::String(GraphState::highestNodeId) + ".";
    }

    for (const juce::ValueTree& arrow : node.getChildWithName(KitUI::CanvasIdentifiers::NodeChildrenIds)) {
        const int target = arrow.getProperty(KitUI::CanvasIdentifiers::Id);

        if (! targets.insert(target).second) {
            return "A node has more than one arrow to the same child.";
        }
    }

    return {};
}

juce::String GraphState::findNodeMapProblem(const juce::ValueTree& restoredNodeMap)
{
    std::unordered_map<int, std::vector<int>> groupMembers;

    std::unordered_set<int> seenIds;

    for (const juce::ValueTree& node : restoredNodeMap) {
        const int nodeId = node.getProperty(KitUI::CanvasIdentifiers::Id);

        const juce::String nodeProblem = findNodeProblem(node);

        if (nodeProblem.isNotEmpty()) {
            return nodeProblem;
        }

        if (! seenIds.insert(nodeId).second) {
            return "Two nodes share the id " + juce::String(nodeId) + ".";
        }

        if (node.getType() == ValueTreeIdentifiers::EncapsulatorData) {
            std::vector<int>& members = groupMembers[nodeId];

            for (const juce::ValueTree& member : node.getChildWithName(ValueTreeIdentifiers::EncapsulatedIds)) {
                members.push_back(member.getProperty(KitUI::CanvasIdentifiers::Id));
            }
        }
    }

    for (const auto& [groupId, members] : groupMembers) {
        if (containsItself(groupMembers, groupId)) {
            return "The group " + juce::String(groupId) + " contains itself.";
        }
    }

    return {};
}

void GraphState::setNodeLimitProperties(juce::ValueTree node, juce::UndoManager* undoManager)
{
    for (const NodePropertyTable::Row& row : NodePropertyTable::rows) {
        if (row.isSetOnCreation) {
            node.setProperty(row.identifier, row.initialValue, undoManager);
        }
    }
}

void GraphState::valueTreeChildAdded(juce::ValueTree& parent, juce::ValueTree& child)
{
    if (parent.getType() == ValueTreeIdentifiers::NodeMap) {
        indexNode(child);
    }
    else if (parent.getType() == KitUI::CanvasIdentifiers::NodeChildrenIds) {
        linkParent(parent.getParent().getProperty(KitUI::CanvasIdentifiers::Id), child.getProperty(KitUI::CanvasIdentifiers::Id));
    }
}

void GraphState::valueTreeChildRemoved(juce::ValueTree& parent, juce::ValueTree& child, int childIndex)
{
    juce::ignoreUnused(childIndex);

    if (parent.getType() == ValueTreeIdentifiers::NodeMap) {
        unindexNode(child);
    }
    else if (parent.getType() == KitUI::CanvasIdentifiers::NodeChildrenIds) {
        unlinkParent(parent.getParent().getProperty(KitUI::CanvasIdentifiers::Id), child.getProperty(KitUI::CanvasIdentifiers::Id));
    }
}

void GraphState::indexNode(const juce::ValueTree& node)
{
    const int nodeId = node.getProperty(KitUI::CanvasIdentifiers::Id);

    nodeIndex[nodeId] = node;

    const juce::ValueTree childIds = node.getChildWithName(KitUI::CanvasIdentifiers::NodeChildrenIds);

    for (int i = 0; i < childIds.getNumChildren(); ++i) {
        linkParent(nodeId, childIds.getChild(i).getProperty(KitUI::CanvasIdentifiers::Id));
    }
}

void GraphState::unindexNode(const juce::ValueTree& node)
{
    const int nodeId = node.getProperty(KitUI::CanvasIdentifiers::Id);

    nodeIndex.erase(nodeId);

    const juce::ValueTree childIds = node.getChildWithName(KitUI::CanvasIdentifiers::NodeChildrenIds);

    for (int i = 0; i < childIds.getNumChildren(); ++i) {
        unlinkParent(nodeId, childIds.getChild(i).getProperty(KitUI::CanvasIdentifiers::Id));
    }
}

void GraphState::linkParent(int parentNodeId, int childNodeId)
{
    std::vector<int>& parents = parentIdsOf[childNodeId];

    if (std::ranges::find(parents, parentNodeId) == parents.end()) {
        parents.push_back(parentNodeId);
    }
}

void GraphState::unlinkParent(int parentNodeId, int childNodeId)
{
    const auto entry = parentIdsOf.find(childNodeId);

    if (entry == parentIdsOf.end()) {
        return;
    }

    std::vector<int>& parents = entry->second;

    std::erase(parents, parentNodeId);

    if (parents.empty()) {
        parentIdsOf.erase(entry);
    }
}

static const juce::Identifier& modulatorIdentifier(NodeInfo::Kind kind)
{
    switch (kind) {
        case NodeInfo::Kind::ModulatorRoot:
            return ValueTreeIdentifiers::ModulatorRootData;

        case NodeInfo::Kind::AlternativeModulator:
            return ValueTreeIdentifiers::AlternativeModulatorData;

        case NodeInfo::Kind::Root:
        case NodeInfo::Kind::Node:
        case NodeInfo::Kind::Alternative:
        case NodeInfo::Kind::TraversalFlag:
        case NodeInfo::Kind::Modulator:
        case NodeInfo::Kind::Encapsulator:
            return ValueTreeIdentifiers::ModulatorData;
    }

    return ValueTreeIdentifiers::ModulatorData;
}

juce::ValueTree GraphState::addModulatorNode(juce::ValueTree parentNode, NodeInfo::Kind kind,
                                             int newNodeId, juce::UndoManager* undoManager)
{
    const NodeProperties parentProperties(parentNode);

    int rootId = parentProperties.rootNodeId;

    juce::ValueTree modulatorNode        {modulatorIdentifier(kind)};
    juce::ValueTree modulatorChildrenIds {KitUI::CanvasIdentifiers::NodeChildrenIds};

    NodeProperties properties(modulatorNode);

    if (kind == NodeInfo::Kind::ModulatorRoot) {
        rootId = newNodeId;
    }

    modulatorNode.addChild(modulatorChildrenIds, -1, undoManager);

    setNodeLimitProperties(modulatorNode, undoManager);

    properties.rootNodeId.setValue(rootId,           undoManager);
    properties.modAmount .setValue(NodePropertyTable::defaultModAmount, undoManager);

    modulatorNode.setProperty(KitUI::CanvasIdentifiers::Id, newNodeId, undoManager);

    if (! parentProperties.nodeColour.isUsingDefault()) {
        properties.nodeColour.setValue(parentProperties.nodeColour, undoManager);
    }

    connectNodes(parentNode.getProperty(KitUI::CanvasIdentifiers::Id), newNodeId, undoManager);

    return modulatorNode;
}

void GraphState::collectDescendants(std::vector<int>& spanNodeIds) const
{
    std::unordered_set<int> spannedIds(spanNodeIds.begin(), spanNodeIds.end());

    std::vector<int> descendantFrontier(spanNodeIds.begin(), spanNodeIds.end() - 1);

    while (! descendantFrontier.empty()) {
        const int nodeId = descendantFrontier.back();
        descendantFrontier.pop_back();

        const juce::ValueTree childIds = getNode(nodeId).getChildWithName(KitUI::CanvasIdentifiers::NodeChildrenIds);

        for (int i = 0; i < childIds.getNumChildren(); ++i) {
            const int childId = childIds.getChild(i).getProperty(KitUI::CanvasIdentifiers::Id);

            const juce::ValueTree child = getNode(childId);

            const NodeInfo::Kind childKind = kindOf(child);

            const NodeProperties childProperties(child);

            const bool isSequenceNode = NodeInfo::kindTraits[childKind].playsNotes;

            if (! isSequenceNode || ! childProperties.encapsulatorId.isUsingDefault() || ! spannedIds.insert(childId).second) {
                continue;
            }

            spanNodeIds.push_back(childId);
            descendantFrontier.push_back(childId);
        }
    }
}

std::unordered_map<int, int> GraphState::searchParentLinks(int startNodeId, int endNodeId) const
{
    std::unordered_map<int, int> previousNodeId;
    std::vector<int>             frontier;
    std::vector<int>             neighbourIds;

    previousNodeId[startNodeId] = startNodeId;
    frontier.push_back(startNodeId);

    while (! frontier.empty() && previousNodeId.count(endNodeId) == 0) {
        std::vector<int> nextFrontier;

        for (const int nodeId : frontier) {
            neighbourIds.clear();

            const juce::ValueTree childIds = getNode(nodeId).getChildWithName(KitUI::CanvasIdentifiers::NodeChildrenIds);

            for (int i = 0; i < childIds.getNumChildren(); ++i) {
                neighbourIds.push_back(childIds.getChild(i).getProperty(KitUI::CanvasIdentifiers::Id));
            }

            const auto parents = parentIdsOf.find(nodeId);

            if (parents != parentIdsOf.end()) {
                neighbourIds.insert(neighbourIds.end(), parents->second.begin(), parents->second.end());
            }

            for (const int neighbourId : neighbourIds) {
                const juce::ValueTree neighbour = getNode(neighbourId);

                const NodeInfo::Kind neighbourKind = kindOf(neighbour);

                const NodeProperties neighbourProperties(neighbour);

                const bool isSequenceNode = NodeInfo::kindTraits[neighbourKind].playsNotes;

                if (! isSequenceNode || ! neighbourProperties.encapsulatorId.isUsingDefault() || previousNodeId.count(neighbourId) > 0) {
                    continue;
                }

                previousNodeId[neighbourId] = nodeId;
                nextFrontier.push_back(neighbourId);
            }
        }

        frontier = std::move(nextFrontier);
    }
    return previousNodeId;
}
