module SequenceTree.Processor;

NodeIndex::NodeIndex(juce::ValueTree& nodes)
    : nodes(nodes)
{
    for (juce::ValueTree node : nodes) {
        valueTreeChildAdded(nodes, node);
    }

    continueFromHighestId();
}

juce::ValueTree NodeIndex::find(int nodeId) const
{
    const auto indexed = nodesById.find(nodeId);

    if (indexed == nodesById.end()) {
        return {};
    }

    return indexed->second;
}

std::span<const int> NodeIndex::parentsOf(int nodeId) const
{
    const auto parents = parentIdsOf.find(nodeId);

    if (parents == parentIdsOf.end()) {
        return {};
    }

    return parents->second;
}

int NodeIndex::allocateId()
{
    do {
        if (lastAllocatedId >= highestId) {
            lastAllocatedId = lowestId - 1;
        }

        ++lastAllocatedId;
    } while (nodesById.contains(lastAllocatedId));

    return lastAllocatedId;
}

void NodeIndex::continueFromHighestId()
{
    lastAllocatedId = 0;

    for (const auto& [nodeId, node] : nodesById) {
        lastAllocatedId = std::max(lastAllocatedId, nodeId);
    }
}

void NodeIndex::valueTreeChildAdded(juce::ValueTree& parent, juce::ValueTree& child)
{
    const int childId = JuceKit::CanvasTree::idOf(child);

    if (parent == nodes) {
        nodesById[childId] = child;

        for (const int targetId : JuceKit::CanvasTree::targetsOf(child)) {
            linkParent(childId, targetId);
        }
    }
    else if (parent.hasType(JuceKit::CanvasIdentifiers::NodeChildrenIds)) {
        const int parentId = JuceKit::CanvasTree::idOf(parent.getParent());

        linkParent(parentId, childId);
    }
}

void NodeIndex::valueTreeChildRemoved(juce::ValueTree& parent, juce::ValueTree& child, int)
{
    const int childId = JuceKit::CanvasTree::idOf(child);

    if (parent == nodes) {
        nodesById.erase(childId);

        for (const int targetId : JuceKit::CanvasTree::targetsOf(child)) {
            unlinkParent(childId, targetId);
        }
    }
    else if (parent.hasType(JuceKit::CanvasIdentifiers::NodeChildrenIds)) {
        const int parentId = JuceKit::CanvasTree::idOf(parent.getParent());

        unlinkParent(parentId, childId);
    }
}

void NodeIndex::linkParent(int parentId, int childId)
{
    std::vector<int>& parents = parentIdsOf[childId];

    if (! std::ranges::contains(parents, parentId)) {
        parents.push_back(parentId);
    }
}

void NodeIndex::unlinkParent(int parentId, int childId)
{
    const auto entry = parentIdsOf.find(childId);

    if (entry == parentIdsOf.end()) {
        return;
    }

    std::erase(entry->second, parentId);

    if (entry->second.empty()) {
        parentIdsOf.erase(entry);
    }
}
