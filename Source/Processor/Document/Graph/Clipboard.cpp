module SequenceTree.Processor;

void Clipboard::copy(std::span<const int> selectedIds)
{
    const std::vector<int> ids = withEncapsulatedMembers(selectedIds);

    juce::ValueTree copied { ValueTreeIdentifiers::SelectionClipboard };

    for (const int nodeId : ids) {
        const juce::ValueTree node = graphState.nodeIndex.find(nodeId);

        if (! node.isValid() || node.getType() == ValueTreeIdentifiers::EncapsulatorData) {
            continue;
        }

        juce::ValueTree copiedNode = node.createCopy();

        NodeProperties copiedProperties(copiedNode);

        copiedProperties.encapsulatorId.resetToDefault(JuceKit::Edit::untracked);

        copied.addChild(copiedNode, -1, JuceKit::Edit::untracked);
    }

    for (const juce::ValueTree& encapsulator : encapsulatorsCovering(ids)) {
        copied.addChild(encapsulator.createCopy(), -1, JuceKit::Edit::untracked);
    }

    contents = copied;

    copiedChordMemberIds      .clear();
    copiedIdsWithParentOutside.clear();
    copiedRootTraversals      .clear();

    for (const juce::ValueTree& node : clipboardNodes()) {
        const NodeProperties properties(node);

        const int nodeId     = JuceKit::CanvasTree::idOf(node);
        const int rootNodeId = properties.rootNodeId;

        if (wasChordMember(node)) {
            copiedChordMemberIds.insert(nodeId);
        }

        if (hasParentOutsideCopy(nodeId)) {
            copiedIdsWithParentOutside.insert(nodeId);
        }

        const juce::ValueTree rootTraversals =
            graphState.nodeIndex.find(rootNodeId).getChildWithName(ValueTreeIdentifiers::TraversalChildrenIds);

        if (rootTraversals.isValid()) {
            copiedRootTraversals[rootNodeId] = rootTraversals.createCopy();
        }
    }
}

std::vector<int> Clipboard::pasteAt(juce::Point<int> canvasPoint)
{
    const JuceKit::Edit edit = JuceKit::Edit::begin(undoManager);

    const PasteLayout      layout = buildPasteLayout();
    const juce::Point<int> offset = canvasPoint - pastedCentre(layout);

    insertClipboardNodes(layout, offset, edit);
    connectClipboardNodes(layout, edit);
    restoreDanglingArrows(layout, edit);

    graphState.traversals.addMissingData(edit);

    std::vector<int> pastedIds = createPastedEncapsulators(layout, edit);

    for (const auto& [originalId, newId] : layout.idMap) {
        pastedIds.push_back(newId);
    }

    return pastedIds;
}

void Clipboard::insertClipboardNodes(const PasteLayout& layout, juce::Point<int> offset, JuceKit::Edit edit) const
{
    for (const juce::ValueTree& source : pastedSources(layout)) {
        const int originalId   = JuceKit::CanvasTree::idOf(source);
        const int newId        = layout.idMap.at(originalId);
        const int pastedRootId = layout.rootIdOf.at(originalId);

        juce::ValueTree node = buildPastedNode(source, layout.promotedToRoot.count(originalId) > 0, edit);

        NodeProperties properties(node);

        JuceKit::CanvasTree::setId(node, newId, JuceKit::Edit::untracked);

        properties.rootNodeId.setValue(pastedRootId, JuceKit::Edit::untracked);

        const juce::Point<int> copiedPosition = JuceKit::CanvasTree::positionOf(node);
        const juce::Point<int> pastedPosition = copiedPosition + offset;

        JuceKit::CanvasTree::setPosition(node, pastedPosition, JuceKit::Edit::untracked);

        JuceKit::CanvasTree::arrowsOf(node).removeAllChildren(JuceKit::Edit::untracked);

        const juce::ValueTree danglingArrows = JuceKit::CanvasTree::danglingArrowsOf(node);
        if (danglingArrows.isValid()) {
            node.removeChild(danglingArrows, JuceKit::Edit::untracked);
        }

        graphState.nodeMap.addChild(node, -1, edit);
    }
}

void Clipboard::connectClipboardNodes(const PasteLayout& layout, JuceKit::Edit edit) const
{
    for (const juce::ValueTree& source : pastedSources(layout)) {
        const int sourceId = JuceKit::CanvasTree::idOf(source);
        const int parentId = layout.idMap.at(sourceId);

        const juce::ValueTree childrenIds = JuceKit::CanvasTree::arrowsOf(source);

        for (int child = 0; child < childrenIds.getNumChildren(); ++child) {
            const juce::ValueTree childId = childrenIds.getChild(child);
            const int  originalChildId    = JuceKit::CanvasTree::idOf(childId);
            const auto copiedChild        = layout.idMap.find(originalChildId);

            if (copiedChild != layout.idMap.end()) {
                const juce::ValueTree copiedChildNode = JuceKit::CanvasTree::withId(contents, originalChildId);

                const NodeProperties copiedChildProperties(copiedChildNode);

                NodeProperties pastedChildProperties(graphState.nodeIndex.find(copiedChild->second));

                graphState.connectNodes(parentId, copiedChild->second, edit);

                if (copiedChildProperties.nodeColour.isUsingDefault()) {
                    pastedChildProperties.nodeColour.resetToDefault(edit);
                }
                else {
                    pastedChildProperties.nodeColour.setValue(copiedChildProperties.nodeColour, edit);
                }

                juce::ValueTree pastedArrow = graphState.getConnection(parentId, copiedChild->second);

                const juce::ValueTree disabledTraversals = childId.getChildWithName(ValueTreeIdentifiers::DisabledTraversalIds);

                const ArrowProperties sourceProperties(childId);

                ArrowProperties pastedProperties(pastedArrow);

                ArrowBindingOps::setArrowInfo(pastedArrow, ArrowBindingOps::getArrowInfo(childId), edit);

                if (disabledTraversals.isValid()) {
                    juce::ValueTree pastedDisabledTraversals = disabledTraversals.createCopy();

                    pastedArrow.addChild(pastedDisabledTraversals, -1, edit);
                }

                if (! sourceProperties.pitchOffset.isUsingDefault()) {
                    const int sourcePitchOffset = sourceProperties.pitchOffset;

                    pastedProperties.pitchOffset.setValue(sourcePitchOffset, edit);
                }
            }
        }
    }
}

void Clipboard::restoreDanglingArrows(const PasteLayout& layout, JuceKit::Edit edit) const
{
    for (const juce::ValueTree& source : pastedSources(layout)) {
        const juce::ValueTree danglingArrows = JuceKit::CanvasTree::danglingArrowsOf(source);
        if (!danglingArrows.isValid()) {
            continue;
        }

        const int sourceId = JuceKit::CanvasTree::idOf(source);
        const int pastedId = layout.idMap.at(sourceId);

        juce::ValueTree node = graphState.nodeIndex.find(pastedId);
        if (node.isValid()) {
            node.addChild(danglingArrows.createCopy(), -1, edit);
        }
    }
}

void Clipboard::addRootTraversals(juce::ValueTree node, int originalRootId, JuceKit::Edit edit) const
{
    juce::ValueTree traversals = node.getChildWithName(ValueTreeIdentifiers::TraversalChildrenIds);

    if (!traversals.isValid()) {
        traversals = juce::ValueTree(ValueTreeIdentifiers::TraversalChildrenIds);
        node.addChild(traversals, -1, JuceKit::Edit::untracked);
    }

    if (traversals.getNumChildren() > 0) {
        return;
    }

    const auto inheritedTraversals = copiedRootTraversals.find(originalRootId);

    if (inheritedTraversals != copiedRootTraversals.end() && inheritedTraversals->second.getNumChildren() > 0) {
        for (int i = 0; i < inheritedTraversals->second.getNumChildren(); ++i) {
            traversals.addChild(inheritedTraversals->second.getChild(i).createCopy(), -1, JuceKit::Edit::untracked);
        }
        return;
    }

    graphState.traversals.addTraversalData(TraversalState::defaultTraversalId, edit);

    juce::ValueTree traversalId { ValueTreeIdentifiers::TraversalId };

    TraversalReferenceProperties reference(traversalId);

    reference.traversalId.setValue(TraversalState::defaultTraversalId, JuceKit::Edit::untracked);

    traversals.addChild(traversalId, -1, JuceKit::Edit::untracked);
}

bool Clipboard::wasChordMember(const juce::ValueTree& source) const
{
    if (source.getType() != ValueTreeIdentifiers::NodeData) {
        return false;
    }

    const juce::ValueTree parent = graphState.getNodeParent(JuceKit::CanvasTree::idOf(source));

    if (!parent.isValid()) {
        return false;
    }

    const juce::ValueTree connection = JuceKit::CanvasTree::arrowTo(parent, JuceKit::CanvasTree::idOf(source));

    const juce::Point<int> length = JuceKit::CanvasTree::positionOf(source) - JuceKit::CanvasTree::positionOf(parent);

    const ArrowInfo::Settings connectionInfo = ArrowBindingOps::getArrowInfo(connection);

    return ArrowInfo::Settings::durationFromDelta(connectionInfo, length.x, length.y) == 0;
}

bool Clipboard::hasParentOutsideCopy(int nodeId) const
{
    const juce::ValueTree parent = graphState.getNodeParent(nodeId);

    return !parent.isValid() || !JuceKit::CanvasTree::withId(contents, JuceKit::CanvasTree::idOf(parent)).isValid();
}

namespace {
    bool isRootNodeType(const juce::ValueTree& node)
    {
        return node.getType() == ValueTreeIdentifiers::RootNodeData
            || node.getType() == ValueTreeIdentifiers::ModulatorRootData;
    }

    bool canBecomeRoot(const juce::ValueTree& node)
    {
        return node.getType() == ValueTreeIdentifiers::NodeData
            || node.getType() == ValueTreeIdentifiers::ModulatorData;
    }

    juce::Identifier rootTypeFor(const juce::ValueTree& node)
    {
        if (node.getType() == ValueTreeIdentifiers::ModulatorData) {
            return ValueTreeIdentifiers::ModulatorRootData;
        }

        return ValueTreeIdentifiers::RootNodeData;
    }
}

std::optional<int> Clipboard::chooseComponentHead(const PasteLayout& layout, const std::set<int>& component) const
{
    std::optional<int> firstPromotable;

    for (const juce::ValueTree& node : pastedSources(layout)) {
        const int nodeId = JuceKit::CanvasTree::idOf(node);

        if (component.count(nodeId) == 0 || !canBecomeRoot(node)) {
            continue;
        }

        if (copiedIdsWithParentOutside.count(nodeId) > 0) {
            return nodeId;
        }

        if (! firstPromotable.has_value()) {
            firstPromotable = nodeId;
        }
    }

    return firstPromotable;
}

Clipboard::PasteLayout Clipboard::buildPasteLayout() const
{
    PasteLayout layout;

    auto isDiscarded = [&layout](int nodeId) { return layout.discarded.count(nodeId) > 0; };

    layout.parentsOf = mapClipboardParents();
    layout.discarded = findDiscardedOrphans(layout.parentsOf);

    for (auto link = layout.parentsOf.begin(); link != layout.parentsOf.end(); ) {
        std::erase_if(link->second, isDiscarded);

        if (isDiscarded(link->first) || link->second.empty()) {
            link = layout.parentsOf.erase(link);
        }
        else {
            link = std::next(link);
        }
    }

    layout.promotedToRoot = findOrphansToPromote(layout);

    for (std::set<int> heads = findRootlessHeads(layout); ! heads.empty(); heads = findRootlessHeads(layout)) {
        layout.promotedToRoot.merge(heads);
    }

    layout.discarded.merge(findUnreachedNodes(layout));

    layout.idMap    = allocatePastedIds(layout);
    layout.rootIdOf = resolvePastedRootIds(layout);

    return layout;
}

juce::ValueTree Clipboard::buildPastedNode(const juce::ValueTree& source, bool promoteToRoot, JuceKit::Edit edit) const
{
    juce::Identifier nodeType = source.getType();

    if (promoteToRoot) {
        nodeType = rootTypeFor(source);
    }

    juce::ValueTree node { nodeType };

    node.copyPropertiesFrom(source, JuceKit::Edit::untracked);

    for (int i = 0; i < source.getNumChildren(); ++i) {
        node.addChild(source.getChild(i).createCopy(), -1, JuceKit::Edit::untracked);
    }

    if (promoteToRoot && node.getType() == ValueTreeIdentifiers::RootNodeData) {
        NodeProperties properties(node);

        const NodeProperties sourceProperties(source);

        properties.loopLimit.setValue(properties.loopLimit.getDefault(), JuceKit::Edit::untracked);

        addRootTraversals(node, sourceProperties.rootNodeId, edit);
    }

    return node;
}

juce::Point<int> Clipboard::pastedCentre(const PasteLayout& layout) const
{
    juce::Rectangle<int> extent;
    bool                 started = false;

    for (const juce::ValueTree& node : pastedSources(layout)) {
        const juce::Point<int> position = JuceKit::CanvasTree::positionOf(node);

        juce::Rectangle<int> nodeExtent(position.x, position.y, 1, 1);

        if (started) {
            nodeExtent = extent.getUnion(nodeExtent);
        }

        extent  = nodeExtent;
        started = true;
    }

    return extent.getCentre();
}

std::vector<int> Clipboard::withEncapsulatedMembers(std::span<const int> nodeIds) const
{
    std::vector<int> ids;
    std::set<int>    gathered;

    for (const int nodeId : nodeIds) {
        if (gathered.insert(nodeId).second) {
            ids.push_back(nodeId);
        }

        for (const int memberNodeId : graphState.encapsulation.memberIds(nodeId)) {
            if (gathered.insert(memberNodeId).second) {
                ids.push_back(memberNodeId);
            }
        }
    }

    return ids;
}

std::vector<int> Clipboard::createPastedEncapsulators(const PasteLayout& layout, JuceKit::Edit edit) const
{
    std::vector<int> encapsulatorIds;

    for (int i = 0; i < contents.getNumChildren(); ++i) {
        const juce::ValueTree source = contents.getChild(i);

        if (source.getType() != ValueTreeIdentifiers::EncapsulatorData) {
            continue;
        }

        const juce::ValueTree memberIds = source.getChildWithName(ValueTreeIdentifiers::EncapsulatedIds);

        std::vector<int> pastedMemberIds;

        for (int member = 0; member < memberIds.getNumChildren(); ++member) {
            const int  originalMemberId = JuceKit::CanvasTree::idOf(memberIds.getChild(member));
            const auto pastedMember     = layout.idMap.find(originalMemberId);

            if (pastedMember != layout.idMap.end()) {
                pastedMemberIds.push_back(pastedMember->second);
            }
        }

        const bool everyMemberPasted = ! pastedMemberIds.empty()
                                    && static_cast<int>(pastedMemberIds.size()) == memberIds.getNumChildren();

        if (! everyMemberPasted) {
            continue;
        }

        const juce::ValueTree encapsulator = NodeFactory(graphState, edit).createEncapsulator(pastedMemberIds);

        encapsulatorIds.push_back(JuceKit::CanvasTree::idOf(encapsulator));
    }

    return encapsulatorIds;
}

std::vector<juce::ValueTree> Clipboard::encapsulatorsCovering(std::span<const int> nodeIds) const
{
    const std::set<int> covered { nodeIds.begin(), nodeIds.end() };

    std::set<int>                visitedEncapsulatorIds;
    std::vector<juce::ValueTree> encapsulators;

    for (const int nodeId : nodeIds) {
        const juce::ValueTree node = graphState.nodeIndex.find(nodeId);

        const NodeProperties properties(node);

        int encapsulatorId = properties.encapsulatorId;

        if (node.getType() == ValueTreeIdentifiers::EncapsulatorData) {
            encapsulatorId = nodeId;
        }

        if (encapsulatorId == NodeInfo::noEncapsulatorId || ! visitedEncapsulatorIds.insert(encapsulatorId).second) {
            continue;
        }

        const std::vector<int> memberNodeIds = graphState.encapsulation.memberIds(encapsulatorId);

        bool coversAllMembers = ! memberNodeIds.empty();

        for (const int memberNodeId : memberNodeIds) {
            if (covered.count(memberNodeId) == 0) {
                coversAllMembers = false;
            }
        }

        if (coversAllMembers) {
            encapsulators.push_back(graphState.nodeIndex.find(encapsulatorId));
        }
    }

    return encapsulators;
}

std::vector<juce::ValueTree> Clipboard::clipboardNodes() const
{
    std::vector<juce::ValueTree> nodes;

    for (int i = 0; i < contents.getNumChildren(); ++i) {
        const juce::ValueTree node = contents.getChild(i);

        if (node.getType() != ValueTreeIdentifiers::EncapsulatorData) {
            nodes.push_back(node);
        }
    }

    return nodes;
}

std::vector<juce::ValueTree> Clipboard::pastedSources(const PasteLayout& layout) const
{
    std::vector<juce::ValueTree> sources;

    for (const juce::ValueTree& node : clipboardNodes()) {
        const int nodeId = JuceKit::CanvasTree::idOf(node);

        if (layout.discarded.count(nodeId) == 0) {
            sources.push_back(node);
        }
    }

    return sources;
}

std::map<int, std::set<int>> Clipboard::mapClipboardParents() const
{
    const std::vector<juce::ValueTree> nodes = clipboardNodes();

    std::map<int, std::set<int>> parentsOf;

    std::set<int> nonRootIds;

    for (const juce::ValueTree& node : nodes) {
        const int nodeId = JuceKit::CanvasTree::idOf(node);

        if (! isRootNodeType(node)) {
            nonRootIds.insert(nodeId);
        }
    }

    for (const juce::ValueTree& parent : nodes) {
        const int parentId = JuceKit::CanvasTree::idOf(parent);

        const juce::ValueTree childrenIds = JuceKit::CanvasTree::arrowsOf(parent);

        for (const juce::ValueTree& childIdTree : childrenIds) {
            const int childId = JuceKit::CanvasTree::idOf(childIdTree);

            if (nonRootIds.count(childId) > 0) {
                parentsOf[childId].insert(parentId);
            }
        }
    }

    return parentsOf;
}

std::map<int,int> Clipboard::allocatePastedIds(const PasteLayout& layout) const
{
    std::map<int,int> idMap;

    for (const juce::ValueTree& node : pastedSources(layout)) {
        const int originalId = JuceKit::CanvasTree::idOf(node);

        idMap[originalId] = graphState.nodeIndex.allocateId();
    }

    return idMap;
}

std::map<int,int> Clipboard::resolvePastedRootIds(const PasteLayout& layout) const
{
    std::map<int,int> rootIdOf;

    for (const juce::ValueTree& node : pastedSources(layout)) {
        const int nodeId = JuceKit::CanvasTree::idOf(node);

        std::vector<int> ancestorIds { nodeId };

        std::set<int> visited { nodeId };

        for (std::size_t next = 0; next < ancestorIds.size() && rootIdOf.count(nodeId) == 0; ++next) {
            const int ancestorId = ancestorIds[next];

            const juce::ValueTree ancestor = JuceKit::CanvasTree::withId(contents, ancestorId);

            const auto parents = layout.parentsOf.find(ancestorId);

            if (isRootNodeType(ancestor) || layout.promotedToRoot.count(ancestorId) > 0) {
                rootIdOf[nodeId] = layout.idMap.at(ancestorId);
            }
            else if (parents != layout.parentsOf.end()) {
                for (const int parentId : parents->second) {
                    if (visited.insert(parentId).second) {
                        ancestorIds.push_back(parentId);
                    }
                }
            }
        }
    }

    return rootIdOf;
}

std::set<int> Clipboard::findDiscardedOrphans(const std::map<int, std::set<int>>& parentsOf) const
{
    const std::vector<juce::ValueTree> nodes = clipboardNodes();

    std::set<int> discarded;

    auto isDiscarded = [&discarded](int nodeId) { return discarded.count(nodeId) > 0; };

    for (bool foundMore = true; foundMore; ) {
        foundMore = false;

        for (const juce::ValueTree& node : nodes) {
            const int nodeId = JuceKit::CanvasTree::idOf(node);

            if (discarded.count(nodeId) > 0 || isRootNodeType(node)) {
                continue;
            }

            const auto parents  = parentsOf.find(nodeId);
            const bool orphaned = parents == parentsOf.end() || std::ranges::all_of(parents->second, isDiscarded);

            if (orphaned && (!canBecomeRoot(node) || copiedChordMemberIds.count(nodeId) > 0)) {
                discarded.insert(nodeId);
                foundMore = true;
            }
        }
    }

    return discarded;
}

std::set<int> Clipboard::findOrphansToPromote(const PasteLayout& layout) const
{
    std::set<int> promoted;

    for (const juce::ValueTree& node : clipboardNodes()) {
        const int nodeId = JuceKit::CanvasTree::idOf(node);

        if (layout.discarded.count(nodeId) > 0 || isRootNodeType(node)) {
            continue;
        }

        if (layout.parentsOf.count(nodeId) == 0) {
            promoted.insert(nodeId);
        }
    }

    return promoted;
}

std::set<int> Clipboard::findRootlessHeads(const PasteLayout& layout) const
{
    const std::set<int> unreached = findUnreachedNodes(layout);

    std::map<int, std::vector<int>> adjacency;

    std::set<int> visited;
    std::set<int> heads;

    for (const auto& [childId, parentIds] : layout.parentsOf) {
        for (const int parentId : parentIds) {
            adjacency[childId].push_back(parentId);
            adjacency[parentId].push_back(childId);
        }
    }

    for (const int startId : unreached) {
        if (! visited.insert(startId).second) {
            continue;
        }

        std::set<int>    component { startId };
        std::vector<int> frontier  { startId };

        while (! frontier.empty()) {
            const int current = frontier.back();

            frontier.pop_back();

            for (const int neighbour : adjacency[current]) {
                if (unreached.count(neighbour) > 0 && visited.insert(neighbour).second) {
                    component.insert(neighbour);

                    frontier.push_back(neighbour);
                }
            }
        }

        const std::optional<int> head = chooseComponentHead(layout, component);

        if (head.has_value()) {
            heads.insert(*head);
        }
    }

    return heads;
}

std::set<int> Clipboard::findUnreachedNodes(const PasteLayout& layout) const
{
    std::map<int, std::vector<int>> childrenOf;

    std::set<int> reached;
    std::set<int> unreached;

    std::vector<int> frontier;

    for (const auto& [childId, parentIds] : layout.parentsOf) {
        for (const int parentId : parentIds) {
            childrenOf[parentId].push_back(childId);
        }
    }

    for (const juce::ValueTree& node : pastedSources(layout)) {
        const int nodeId = JuceKit::CanvasTree::idOf(node);

        if (isRootNodeType(node) || layout.promotedToRoot.count(nodeId) > 0) {
            reached.insert(nodeId);

            frontier.push_back(nodeId);
        }
    }

    while (! frontier.empty()) {
        const int current = frontier.back();

        frontier.pop_back();

        for (const int childId : childrenOf[current]) {
            if (reached.insert(childId).second) {
                frontier.push_back(childId);
            }
        }
    }

    for (const juce::ValueTree& node : pastedSources(layout)) {
        const int nodeId = JuceKit::CanvasTree::idOf(node);

        if (reached.count(nodeId) == 0) {
            unreached.insert(nodeId);
        }
    }

    return unreached;
}
