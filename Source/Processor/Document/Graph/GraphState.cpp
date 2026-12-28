module SequenceTree.Processor;

import "JuceKit/JuceProcessor.h";

juce::ValueTree GraphState::addRootNode(JuceKit::Edit edit)
{
    const int rootId = nodeIndex.allocateId();

    juce::ValueTree rootNode             {ValueTreeIdentifiers::RootNodeData};
    juce::ValueTree nodeChildrenIds      {JuceKit::CanvasIdentifiers::NodeChildrenIds};
    juce::ValueTree midiNotesData        {ValueTreeIdentifiers::MidiNotesData};
    juce::ValueTree traversalChildrenIds {ValueTreeIdentifiers::TraversalChildrenIds};

    NodeProperties properties(rootNode);

    rootNode.addChild(midiNotesData,        -1, edit);
    rootNode.addChild(nodeChildrenIds,      -1, edit);
    rootNode.addChild(traversalChildrenIds, -1, edit);

    DocumentSchema::setInitialValues(rootNode, edit);

    properties.loopLimit .setValue(properties.loopLimit.getDefault(), edit);
    properties.rootNodeId.setValue(rootId,                            edit);

    JuceKit::CanvasTree::setId(rootNode, rootId, edit);

    nodeMap.addChild(rootNode, -1, edit);

    return rootNode;
}

juce::ValueTree GraphState::addChildNode(int parentNodeId, const juce::Identifier& nodeType,
                                         JuceKit::Edit edit)
{
    juce::ValueTree parentNode = nodeIndex.find(parentNodeId);

    if (!parentNode.isValid() || !JuceKit::CanvasTree::arrowsOf(parentNode).isValid()) {
        return {};
    }

    const NodeProperties parentProperties(parentNode);

    const int rootId    = parentProperties.rootNodeId;
    const int newNodeId = nodeIndex.allocateId();

    juce::ValueTree node            {nodeType};
    juce::ValueTree nodeChildrenIds {JuceKit::CanvasIdentifiers::NodeChildrenIds};
    juce::ValueTree midiNotesData   {ValueTreeIdentifiers::MidiNotesData};

    NodeProperties properties(node);

    node.addChild(nodeChildrenIds, -1, edit);
    node.addChild(midiNotesData,   -1, edit);

    DocumentSchema::setInitialValues(node, edit);

    properties.rootNodeId.setValue(rootId, edit);

    JuceKit::CanvasTree::setId(node, newNodeId, edit);

    if (! parentProperties.nodeColour.isUsingDefault()) {
        properties.nodeColour.setValue(parentProperties.nodeColour, edit);
    }

    connectNodes(parentNodeId, newNodeId, edit);

    nodeMap.addChild(node, -1, edit);

    return node;
}

juce::ValueTree GraphState::addTraversalFlagNode(int parentNodeId, JuceKit::Edit edit)
{
    [[maybe_unused]] const NodeInfo::Kind parentKind = kindOf(nodeIndex.find(parentNodeId));

    jassert(NodeInfo::kindTraits[parentKind].playsNotes || parentKind == NodeInfo::Kind::TraversalFlag);

    juce::ValueTree node = addChildNode(parentNodeId, ValueTreeIdentifiers::TraversalFlagData, edit);
    juce::ValueTree traversalChildrenIds {ValueTreeIdentifiers::TraversalChildrenIds};

    NodeProperties properties(node);

    node.addChild(traversalChildrenIds, -1, edit);

    properties.traversalFlagValue.setValue(0, edit);

    return node;
}

juce::ValueTree GraphState::addModulator(int parentNodeId, NodeInfo::Kind kind, JuceKit::Edit edit)
{
    juce::ValueTree parentNode = nodeIndex.find(parentNodeId);

    [[maybe_unused]] const NodeInfo::KindTraits& parentTraits  = NodeInfo::kindTraits[kindOf(parentNode)];
    [[maybe_unused]] const NodeInfo::KindTraits& newNodeTraits = NodeInfo::kindTraits[kind];

    [[maybe_unused]] const bool parentFitsKind = (kind == NodeInfo::Kind::ModulatorRoot && parentTraits.playsNotes)
                                              || (kind != NodeInfo::Kind::ModulatorRoot && parentTraits.isModulator);

    jassert(parentNode.isValid());
    jassert(newNodeTraits.isModulator);
    jassert(parentFitsKind);

    const int newNodeId = nodeIndex.allocateId();

    juce::ValueTree modulatorNode = addModulatorNode(parentNode, kind, newNodeId, edit);

    nodeMap.addChild(modulatorNode, -1, edit);

    return modulatorNode;
}

juce::ValueTree GraphState::getNodeParent(int nodeId) const
{
    std::vector<int>        frontier {nodeId};
    std::unordered_set<int> visited  {nodeId};

    while (! frontier.empty()) {
        const int currentId = frontier.front();
        frontier.erase(frontier.begin());

        for (const int parentId : nodeIndex.parentsOf(currentId)) {
            const juce::ValueTree parent = nodeIndex.find(parentId);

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
    juce::ValueTree node      = nodeIndex.find(nodeId);
    juce::ValueTree midiNotes = node.getChildWithName(ValueTreeIdentifiers::MidiNotesData);

    if (! node.isValid() || ! midiNotes.isValid()) {
        return {};
    }

    return midiNotes;
}

juce::ValueTree GraphState::getConnection(int parentNodeId, int childNodeId) const
{
    const juce::ValueTree parentNode = nodeIndex.find(parentNodeId);

    return JuceKit::CanvasTree::arrowTo(parentNode, childNodeId);
}

GraphState::ArrowOwnership GraphState::ownershipOf(int startNodeId, int endNodeId) const
{
    if (getConnection(startNodeId, endNodeId).isValid()) {
        return { startNodeId, endNodeId };
    }

    return { endNodeId, startNodeId };
}

void GraphState::connectNodes(int parentNodeId, int childNodeId, JuceKit::Edit edit)
{
    juce::ValueTree parentNode = nodeIndex.find(parentNodeId);
    juce::ValueTree childNode  = nodeIndex.find(childNodeId);

    if (!parentNode.isValid() || parentNodeId == childNodeId || getConnection(parentNodeId, childNodeId).isValid()) {
        return;
    }

    const NodeInfo::Kind parentKind = kindOf(parentNode);

    juce::ValueTree childId {ValueTreeIdentifiers::NodeId};
    JuceKit::CanvasTree::setId(childId, childNodeId, edit);

    ArrowInfo::Settings arrowInfo;

    if (NodeInfo::kindTraits[parentKind].isAlternative) {
        arrowInfo.xBinding = ArrowInfo::Binding::NoBind;
        arrowInfo.yBinding = ArrowInfo::Binding::DurationBind;
    }

    ArrowBindingOps::setArrowInfo(childId, arrowInfo, edit);

    JuceKit::CanvasTree::arrowsOf(parentNode).addChild(childId, -1, edit);

    if (! childNode.isValid()) {
        return;
    }

    const NodeProperties parentProperties(parentNode);

    NodeProperties childProperties(childNode);

    if (! parentProperties.nodeColour.isUsingDefault()) {
        childProperties.nodeColour.setValue(parentProperties.nodeColour, edit);
    }
    else {
        childProperties.nodeColour.resetToDefault(edit);
    }
}

void GraphState::disconnectNodes(int parentNodeId, int childNodeId, JuceKit::Edit edit)
{
    const juce::ValueTree connection = getConnection(parentNodeId, childNodeId);

    if (connection.isValid()) {
        connection.getParent().removeChild(connection, edit);
    }
}

void GraphState::removeNode(int nodeId, JuceKit::Edit edit)
{
    juce::ValueTree node = nodeIndex.find(nodeId);
    jassert(node.isValid());

    if (node.getType() == ValueTreeIdentifiers::EncapsulatorData) {
        encapsulation.removeGroup(nodeId, edit);
        return;
    }

    const NodeProperties properties(node);

    const std::span<const int> parents = nodeIndex.parentsOf(nodeId);

    const std::vector<int> parentIds(parents.begin(), parents.end());

    const int encapsulatorId = properties.encapsulatorId;

    nodeMap.removeChild(node, edit);

    for (const int parentId : parentIds) {
        disconnectNodes(parentId, nodeId, edit);
    }

    encapsulation.removeMember(nodeId, encapsulatorId, edit);
}

void GraphState::addMidiNote(int nodeId, NodeInfo::Note note, JuceKit::Edit edit)
{
    juce::ValueTree node = nodeIndex.find(nodeId);

    jassert(node.isValid());
    jassert(NodeInfo::kindTraits[kindOf(node)].playsNotes);

    juce::ValueTree midiNote {ValueTreeIdentifiers::MidiNoteData};

    NoteProperties properties(midiNote);

    properties.midiPitch   .setValue(note.pitch,       edit);
    properties.midiVelocity.setValue(note.velocity,    edit);
    properties.midiDuration.setValue(note.duration,    edit);
    properties.midiChannel .setValue(note.midiChannel, edit);

    node.getChildWithName(ValueTreeIdentifiers::MidiNotesData).addChild(midiNote, -1, edit);
}

void GraphState::setNodeColour(int nodeId, const juce::String& colourText, JuceKit::Edit edit)
{
    const juce::ValueTree node = nodeIndex.find(nodeId);

    const int encapsulatorId = NodeProperties(node).encapsulatorId;

    const auto targetsInSameGroup = [this, encapsulatorId](int parentId) {
        std::vector<int> targetIds = JuceKit::CanvasTree::targetsOf(nodeIndex.find(parentId));

        std::erase_if(targetIds, [this, encapsulatorId](int targetId) {
            const juce::ValueTree target = nodeIndex.find(targetId);

            const bool isInOtherGroup = encapsulatorId != NodeInfo::noEncapsulatorId && NodeProperties(target).encapsulatorId != encapsulatorId;

            return ! target.isValid() || isInOtherGroup;
        });

        return targetIds;
    };

    std::vector<int> recolouredIds { nodeId };

    jassert(node.isValid());

    if (node.getType() == ValueTreeIdentifiers::EncapsulatorData) {
        const std::vector<int> memberNodeIds = encapsulation.memberIds(nodeId);

        if (! memberNodeIds.empty()) {
            recolouredIds.push_back(memberNodeIds.front());
        }
    }
    else {
        recolouredIds = JuceKit::CanvasTree::reach(recolouredIds, targetsInSameGroup);
    }

    for (const int recolouredId : recolouredIds) {
        NodeProperties(nodeIndex.find(recolouredId)).nodeColour.setValue(colourText, edit);
    }
}

void GraphState::setNodePosition(juce::ValueTree node, NodeInfo::Position nodePosition, JuceKit::Edit edit)
{
    const int nodeId = JuceKit::CanvasTree::idOf(node);

    const juce::Point<int> centre { nodePosition.xPosition, nodePosition.yPosition };

    jassert(node.isValid());

    JuceKit::CanvasTree::setPosition(node, centre, edit);

    NodeProperties(node).radius.setValue(nodePosition.radius, edit);

    arrows.clearArrowDurations(nodeId, { nodeId }, edit);

    arrows.syncPitchBindings(nodeId, edit);
}

void GraphState::shiftNodes(const std::unordered_set<int>& nodeIds, juce::Point<int> offset, JuceKit::Edit edit)
{
    for (const int nodeId : nodeIds) {
        const juce::ValueTree node = nodeIndex.find(nodeId);

        const juce::Point<int> shifted = JuceKit::CanvasTree::positionOf(node) + offset;

        JuceKit::CanvasTree::setPosition(node, shifted, edit);
    }

    for (const int nodeId : nodeIds) {
        arrows.clearArrowDurations(nodeId, nodeIds, edit);

        arrows.syncPitchBindings(nodeId, edit);
    }
}

void GraphState::replaceState(const juce::ValueTree& restoredNodeMap,
                              const juce::ValueTree& restoredTraversalMap)
{
    traversals.map.removeAllChildren(JuceKit::Edit::untracked);
    nodeMap.removeAllChildren(JuceKit::Edit::untracked);

    for (int i = 0; i < restoredTraversalMap.getNumChildren(); ++i) {
        juce::ValueTree restored = restoredTraversalMap.getChild(i).createCopy();

        TraversalProperties properties(restored);

        DocumentSchema::fillMissing(properties.channel,   JuceKit::Edit::untracked);
        DocumentSchema::fillMissing(properties.transpose, JuceKit::Edit::untracked);
        DocumentSchema::fillMissing(properties.velocity,  JuceKit::Edit::untracked);

        traversals.map.addChild(restored, -1, JuceKit::Edit::untracked);
    }

    for (int i = 0; i < restoredNodeMap.getNumChildren(); ++i) {
        nodeMap.addChild(restoredNodeMap.getChild(i).createCopy(), -1, JuceKit::Edit::untracked);
    }

    traversals.addMissingData(JuceKit::Edit::untracked);

    nodeIndex.continueFromHighestId();
}

NodeInfo::Position GraphState::getNodePosition(int nodeId) const
{
    const juce::ValueTree node = nodeIndex.find(nodeId);

    const juce::Point<int> centre = JuceKit::CanvasTree::positionOf(node);

    jassert(node.isValid());

    return { centre.x, centre.y, NodeProperties(node).radius };
}

bool GraphState::connectsToOtherTreeRoot(int parentNodeId, int childNodeId) const
{
    const juce::ValueTree childTree  = nodeIndex.find(childNodeId);
    const juce::ValueTree parentTree = nodeIndex.find(parentNodeId);

    if (childTree.getType() != ValueTreeIdentifiers::RootNodeData) {
        return false;
    }

    if (NodeInfo::kindTraits[kindOf(parentTree)].isModulator) {
        return false;
    }

    const NodeProperties parentProperties(parentTree);

    return parentProperties.rootNodeId != childNodeId;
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
        if (std::ranges::contains(nodeIndex.parentsOf(previousNodeId.at(nodeId)), nodeId)) {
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
    for (int index = 0; index < NodeInfo::kindCount; ++index) {
        const auto kind = static_cast<NodeInfo::Kind>(index);

        if (node.hasType(DocumentSchema::treeOf(kind))) {
            return kind;
        }
    }

    return NodeInfo::Kind::Node;
}

static bool containsItself(const std::unordered_map<int, std::vector<int>>& groupMembers, int groupId)
{
    const auto membersOf = [&groupMembers](int memberId) {
        const auto members = groupMembers.find(memberId);

        if (members == groupMembers.end()) {
            return std::vector<int> {};
        }

        return members->second;
    };

    const std::vector<int> reached = JuceKit::CanvasTree::reach(groupMembers.at(groupId), membersOf);

    return std::ranges::contains(reached, groupId);
}

static juce::String findNodeProblem(const juce::ValueTree& node)
{
    std::unordered_set<int> targets;

    const int nodeId = JuceKit::CanvasTree::idOf(node);

    const bool isUnknownType = GraphState::kindOf(node) == NodeInfo::Kind::Node && node.getType() != ValueTreeIdentifiers::NodeData;

    if (isUnknownType) {
        return "A node has the unknown type " + node.getType().toString() + ".";
    }

    if (nodeId < NodeIndex::lowestId || nodeId > NodeIndex::highestId) {
        return "A node has the id " + juce::String(nodeId) + ", but node ids run from " + juce::String(NodeIndex::lowestId)
             + " to " + juce::String(NodeIndex::highestId) + ".";
    }

    for (const int target : JuceKit::CanvasTree::targetsOf(node)) {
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
        const int nodeId = JuceKit::CanvasTree::idOf(node);

        const juce::String nodeProblem = findNodeProblem(node);

        if (nodeProblem.isNotEmpty()) {
            return nodeProblem;
        }

        if (! seenIds.insert(nodeId).second) {
            return "Two nodes share the id " + juce::String(nodeId) + ".";
        }

        if (node.getType() == ValueTreeIdentifiers::EncapsulatorData) {
            groupMembers[nodeId] = JuceKit::CanvasTree::idsIn(node.getChildWithName(ValueTreeIdentifiers::EncapsulatedIds));
        }
    }

    for (const auto& [groupId, members] : groupMembers) {
        if (containsItself(groupMembers, groupId)) {
            return "The group " + juce::String(groupId) + " contains itself.";
        }
    }

    return {};
}

juce::ValueTree GraphState::addModulatorNode(juce::ValueTree parentNode, NodeInfo::Kind kind,
                                             int newNodeId, JuceKit::Edit edit)
{
    const NodeProperties parentProperties(parentNode);

    int rootId = parentProperties.rootNodeId;

    juce::ValueTree modulatorNode        {DocumentSchema::treeOf(kind)};
    juce::ValueTree modulatorChildrenIds {JuceKit::CanvasIdentifiers::NodeChildrenIds};

    NodeProperties properties(modulatorNode);

    if (kind == NodeInfo::Kind::ModulatorRoot) {
        rootId = newNodeId;
    }

    modulatorNode.addChild(modulatorChildrenIds, -1, edit);

    DocumentSchema::setInitialValues(modulatorNode, edit);

    properties.rootNodeId.setValue(rootId,                            edit);
    properties.modAmount .setValue(properties.modAmount.getDefault(), edit);

    JuceKit::CanvasTree::setId(modulatorNode, newNodeId, edit);

    if (! parentProperties.nodeColour.isUsingDefault()) {
        properties.nodeColour.setValue(parentProperties.nodeColour, edit);
    }

    connectNodes(JuceKit::CanvasTree::idOf(parentNode), newNodeId, edit);

    return modulatorNode;
}

static bool canJoinGroup(const juce::ValueTree& node)
{
    const NodeProperties properties(node);

    const bool playsNotes = NodeInfo::kindTraits[GraphState::kindOf(node)].playsNotes;

    return playsNotes && properties.encapsulatorId.isUsingDefault();
}

void GraphState::collectDescendants(std::vector<int>& spanNodeIds) const
{
    const int lastSpannedId = spanNodeIds.back();

    const std::vector<int> startIds(spanNodeIds.begin(), spanNodeIds.end() - 1);

    const auto targetsThatCanJoin = [this, lastSpannedId](int parentId) {
        std::vector<int> targetIds = JuceKit::CanvasTree::targetsOf(nodeIndex.find(parentId));

        std::erase_if(targetIds, [this, lastSpannedId](int targetId) { return targetId == lastSpannedId || ! canJoinGroup(nodeIndex.find(targetId)); });

        return targetIds;
    };

    const std::vector<int> reached = JuceKit::CanvasTree::reach(startIds, targetsThatCanJoin);

    const auto firstDescendant = reached.begin() + std::ssize(startIds);

    spanNodeIds.insert(spanNodeIds.end(), firstDescendant, reached.end());
}

std::unordered_map<int, int> GraphState::searchParentLinks(int startNodeId, int endNodeId) const
{
    std::unordered_map<int, int> previousNodeId { { startNodeId, startNodeId } };

    std::vector<int> frontier { startNodeId };

    while (! frontier.empty() && ! previousNodeId.contains(endNodeId)) {
        std::vector<int> nextFrontier;

        for (const int nodeId : frontier) {
            const std::span<const int> parentIds = nodeIndex.parentsOf(nodeId);

            std::vector<int> neighbourIds = JuceKit::CanvasTree::targetsOf(nodeIndex.find(nodeId));

            neighbourIds.insert(neighbourIds.end(), parentIds.begin(), parentIds.end());

            for (const int neighbourId : neighbourIds) {
                if (canJoinGroup(nodeIndex.find(neighbourId)) && previousNodeId.try_emplace(neighbourId, nodeId).second) {
                    nextFrontier.push_back(neighbourId);
                }
            }
        }

        frontier = std::move(nextFrontier);
    }

    return previousNodeId;
}
