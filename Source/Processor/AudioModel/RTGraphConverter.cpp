module SequenceTree.Processor;

RTGraphConverter::RTGraphConverter(const GraphState& graphState, const OrnamentLibraries& ornamentLibraries)
    : graphState       (graphState),
      ornamentLibraries(ornamentLibraries)
{
}

GraphSnapshot::NodeMap RTGraphConverter::convert(const juce::ValueTree& rootNodeValueTree) const
{
    std::unordered_map<NodeInfo::Id, juce::ValueTree> tempNodeMap;

    NodeBuildMap builtNodes;

    createRTNodes(rootNodeValueTree, builtNodes, tempNodeMap);

    // Several arrows can lead to one node. Scripts must see the parent saved in the patch,
    // regardless of which arrow the builder followed to reach that node.
    linkRTNodeParents(builtNodes, tempNodeMap);

    createRTNodeConnections(builtNodes, tempNodeMap);

    return freezeNodes(builtNodes);
}

void RTGraphConverter::fillDurationMap(const juce::ValueTree& nodeValueTree, GraphSnapshot::Node& rtNode) const
{
    const bool isAlternative = (nodeValueTree.getType() == ValueTreeIdentifiers::AlternativeNodeData
                             || nodeValueTree.getType() == ValueTreeIdentifiers::AlternativeModulatorData);

    const int storedNodeId = std::to_underlying(rtNode.nodeID);

    for (GraphSnapshot::Connection& connection : rtNode.connections) {
        connection.duration.reset();
        connection.durationRatio = ArrowInfo::defaultDurationRatio;
    }

    rtNode.alternativeArrowDuration.reset();
    rtNode.alternativeArrowDurationRatio = ArrowInfo::defaultDurationRatio;

    rtNode.danglingArrows.clear();

    if (isAlternative) {
        juce::ValueTree parent = graphState.getNodeParent(storedNodeId);

        if (parent.isValid()) {
            const int parentId = JuceKit::CanvasTree::idOf(parent);

            const juce::ValueTree parentArrow = graphState.getConnection(parentId, storedNodeId);

            rtNode.alternativeArrowDuration      = durationTo(parentArrow, nodeValueTree, parent);
            rtNode.alternativeArrowDurationRatio = ArrowBindingOps::getArrowInfo(parentArrow).durationRatio;
        }
    }

    fillConnectionDurations(nodeValueTree, rtNode);

    fillDanglingArrows(nodeValueTree, rtNode);
}

void RTGraphConverter::createRTNodes(juce::ValueTree rootNodeValueTree, NodeBuildMap& builtNodes, std::unordered_map<NodeInfo::Id, juce::ValueTree>& tempNodeMap) const {
    std::vector<juce::ValueTree> stack = {rootNodeValueTree};

    const int builtRootId = JuceKit::CanvasTree::idOf(rootNodeValueTree);

    while(!stack.empty()) {

        juce::ValueTree currentValueTree = stack.back();

        const NodeInfo::Id nodeId { JuceKit::CanvasTree::idOf(currentValueTree) };

        stack.pop_back();

        if (tempNodeMap.count(nodeId) != 0) {
            continue;
        }

        GraphSnapshot::Node rtNode = makeRTNode(currentValueTree, nodeId);

        tempNodeMap[nodeId] = currentValueTree;

        if (rtNode.nodeType != NodeInfo::Kind::TraversalFlag) {
            for (const int childId : JuceKit::CanvasTree::targetsOf(currentValueTree)) {
                const juce::ValueTree childDataTree = graphState.nodeIndex.find(childId);

                const bool isOtherRoot = childDataTree.getType() == ValueTreeIdentifiers::RootNodeData && childId != builtRootId;

                if (!childDataTree.isValid() || isOtherRoot) {
                    continue;
                }

                stack.push_back(childDataTree);
            }
        }

        builtNodes[nodeId] = std::move(rtNode);
    }
}

void RTGraphConverter::linkRTNodeParents(NodeBuildMap& builtNodes, const std::unordered_map<NodeInfo::Id, juce::ValueTree>& tempNodeMap) const
{
    for (auto& [nodeId, rtNode] : builtNodes) {
        const int storedNodeId = std::to_underlying(nodeId);

        const juce::ValueTree parentValueTree = graphState.getNodeParent(storedNodeId);

        const NodeInfo::Id parentId { JuceKit::CanvasTree::idOf(parentValueTree) };

        if (parentValueTree.isValid() && builtNodes.count(parentId) > 0) {
            rtNode.parentId = parentId;
        }
    }

    linkAlternativeChains(builtNodes);

    for (auto& [nodeId, rtNode] : builtNodes) {
        if (rtNode.nodeType == NodeInfo::Kind::TraversalFlag) {
            fillTraversalFlag(tempNodeMap.at(nodeId), rtNode);
        }
    }
}

void RTGraphConverter::linkAlternativeChains(NodeBuildMap& builtNodes) const
{
    const int maximumChainSteps = static_cast<int>(builtNodes.size());

    auto isAlternative = [](const GraphSnapshot::Node& node) { return NodeInfo::kindTraits[node.nodeType].isAlternative; };

    for (auto& [nodeId, rtNode] : builtNodes) {
        NodeInfo::Id firstAlternativeId = nodeId;

        if (! isAlternative(rtNode) || ! rtNode.parentId.has_value() || builtNodes.count(*rtNode.parentId) == 0) {
            continue;
        }

        for (int step = 0; step < maximumChainSteps; ++step) {
            const std::optional<NodeInfo::Id> chainParentId = builtNodes.at(firstAlternativeId).parentId;

            if (! chainParentId.has_value()) {
                break;
            }

            const auto parent = builtNodes.find(*chainParentId);

            if (parent == builtNodes.end() || ! isAlternative(parent->second)) {
                break;
            }

            firstAlternativeId = parent->first;
        }

        const std::optional<NodeInfo::Id> hostId = builtNodes.at(firstAlternativeId).parentId;

        rtNode.alternativeRootId = firstAlternativeId;

        if (! hostId.has_value()) {
            continue;
        }

        const auto host = builtNodes.find(*hostId);

        if (host != builtNodes.end() && ! isAlternative(host->second)) {
            host->second.alternativeRootId = firstAlternativeId;
        }
    }
}

void RTGraphConverter::createRTNodeConnections(NodeBuildMap& builtNodes, std::unordered_map<NodeInfo::Id, juce::ValueTree>& tempNodeMap) const
{
    for (auto& [id, nodeValueTree] : tempNodeMap) {
        if (nodeValueTree.getType() == ValueTreeIdentifiers::TraversalFlagData) {
            continue;
        }

        juce::ValueTree nodeChildrenIds = JuceKit::CanvasTree::arrowsOf(nodeValueTree);

        for (int i = 0; i < nodeChildrenIds.getNumChildren(); i++) {
            juce::ValueTree childIdTree = nodeChildrenIds.getChild(i);

            const int storedChildId = JuceKit::CanvasTree::idOf(childIdTree);

            const NodeInfo::Id childId { storedChildId };

            juce::ValueTree childDataTree = graphState.nodeIndex.find(storedChildId);

            if (!childDataTree.isValid()) {
                continue;
            }

            GraphSnapshot::Connection& connection = connectionFor(builtNodes[id], childId);

            classifyRootConnection(nodeValueTree, childIdTree, childDataTree, connection);

            connection.isSynced = ArrowBindingOps::getArrowInfo(childIdTree).isSynced;

            collectDisabledTraversals(childIdTree, connection.disabledTraversals);
        }
    }
}

void RTGraphConverter::fillConnectionDurations(const juce::ValueTree& nodeValueTree, GraphSnapshot::Node& rtNode) const
{
    if (nodeValueTree.getType() != ValueTreeIdentifiers::TraversalFlagData) {
        juce::ValueTree childIds = JuceKit::CanvasTree::arrowsOf(nodeValueTree);

        for (int i = 0; i < childIds.getNumChildren(); i++) {
            juce::ValueTree childIdTree = childIds.getChild(i);

            const int storedChildId = JuceKit::CanvasTree::idOf(childIdTree);

            const NodeInfo::Id childId { storedChildId };

            juce::ValueTree childTree = graphState.nodeIndex.find(storedChildId);

            if (! childTree.isValid()) {
                continue;
            }

            GraphSnapshot::Connection& connection = connectionFor(rtNode, childId);

            if (childTree.getType() != ValueTreeIdentifiers::AlternativeNodeData && childTree.getType() != ValueTreeIdentifiers::AlternativeModulatorData) {
                connection.duration      = durationTo(childIdTree, nodeValueTree, childTree);
                connection.durationRatio = ArrowBindingOps::getArrowInfo(childIdTree).durationRatio;
            }
        }
    }
}

void RTGraphConverter::fillDanglingArrows(const juce::ValueTree& nodeValueTree, GraphSnapshot::Node& rtNode) const
{
    juce::ValueTree danglingArrows = JuceKit::CanvasTree::danglingArrowsOf(nodeValueTree);

    for (int i = 0; i < danglingArrows.getNumChildren(); i++) {
        juce::ValueTree arrowTree = danglingArrows.getChild(i);

        const juce::Point<int> tip = JuceKit::CanvasTree::tipOf(arrowTree);

        const ArrowProperties arrow(arrowTree);

        const ArrowInfo::Settings arrowInfo = ArrowBindingOps::getArrowInfo(arrowTree);

        GraphSnapshot::Node::DanglingArrow dangling;

        dangling.duration      = ArrowInfo::Settings::durationFromDelta(arrowInfo, tip.x, tip.y);
        dangling.durationRatio = arrowInfo.durationRatio;

        DocumentSchema::loadNumber(arrow.countLimit, NodeInfo::minimumCountLimit, NodeInfo::maximumCountLimit, dangling.countLimit);

        collectDisabledTraversals(arrowTree, dangling.disabledTraversals);

        rtNode.danglingArrows.push_back(std::move(dangling));
    }
}

void RTGraphConverter::fillPlaybackSettings(const NodeProperties& properties, GraphSnapshot::Node& rtNode) const
{
    DocumentSchema::loadNumber(properties.countLimit,        NodeInfo::minimumCountLimit,       NodeInfo::maximumCountLimit,       rtNode.countLimit);
    DocumentSchema::loadNumber(properties.triggerLimit,      NodeInfo::minimumTriggerLimit,     NodeInfo::maximumTriggerLimit,     rtNode.triggerLimit);
    DocumentSchema::loadNumber(properties.switchCountLimit,  NodeInfo::minimumSwitchCountLimit, NodeInfo::maximumSwitchCountLimit, rtNode.switchCountLimit);
    DocumentSchema::loadNumber(properties.subLoopCountLimit, NodeInfo::minimumSubLoopLimit,     NodeInfo::maximumSubLoopLimit,     rtNode.subLoopCountLimit);
    DocumentSchema::loadNumber(properties.repeatValue,       NodeInfo::minimumRepeatValue,      NodeInfo::maximumRepeatValue,      rtNode.repeatValue);
    DocumentSchema::loadNumber(properties.probability,       NodeInfo::minimumProbability,      NodeInfo::maximumProbability,      rtNode.probability);

    if (rtNode.nodeType == NodeInfo::Kind::Root) {
        DocumentSchema::loadNumber(properties.loopLimit, NodeInfo::minimumSubLoopLimit, NodeInfo::maximumSubLoopLimit, rtNode.graphLoopLimit);

        rtNode.subLoopCountLimit = rtNode.graphLoopLimit;
    }

    if (NodeInfo::kindTraits[rtNode.nodeType].isAlternative) {
        rtNode.subLoopCountLimit = NodeInfo::initialSubLoopLimit;
    }

    if (NodeInfo::kindTraits[rtNode.nodeType].isModulator) {
        DocumentSchema::loadNumber(properties.modAmount, NodeInfo::minimumModulatorOffset, NodeInfo::maximumModulatorOffset, rtNode.modulatorPitchOffset);
    }
}

void RTGraphConverter::fillTraversals(const juce::ValueTree& nodeValueTree, GraphSnapshot::Node& rtNode) const
{
    juce::ValueTree nodeValueTreeTraversals = nodeValueTree.getChildWithName(ValueTreeIdentifiers::TraversalChildrenIds);

    for (int i = 0; i < nodeValueTreeTraversals.getNumChildren(); i++) {
        const TraversalReferenceProperties reference(nodeValueTreeTraversals.getChild(i));

        const TraversalInfo::Key key { reference.traversalId, reference.traversalInstance };

        rtNode.traversals.push_back(graphState.traversals.settingsFor(key));
    }
}

void RTGraphConverter::fillEncapsulation(const juce::ValueTree& nodeValueTree, GraphSnapshot::Node& rtNode) const
{
    const NodeProperties properties(nodeValueTree);

    const int encapsulatorId = properties.encapsulatorId;

    const juce::ValueTree encapsulator = graphState.nodeIndex.find(encapsulatorId);

    if (! encapsulator.isValid()) {
        return;
    }

    const std::vector<int> memberNodeIds = graphState.encapsulation.memberIds(encapsulatorId);

    if (memberNodeIds.empty()) {
        return;
    }

    rtNode.encapsulationEntryId = NodeInfo::Id { memberNodeIds.front() };
}

void RTGraphConverter::fillNotes(const juce::ValueTree& nodeValueTree, GraphSnapshot::Node& rtNode) const
{
    juce::ValueTree nodeMidiNotes = nodeValueTree.getChildWithName(ValueTreeIdentifiers::MidiNotesData);

    const int shortestDurationMs = 0;
    const int longestDurationMs  = static_cast<int>(NodeInfo::maximumDurationMs);

    for (int i = 0; i < nodeMidiNotes.getNumChildren(); i++) {
        const NoteProperties note(nodeMidiNotes.getChild(i));

        GraphSnapshot::Note rtNote;

        DocumentSchema::loadNumber(note.midiPitch,    NodeInfo::minimumMidiPitch,   NodeInfo::maximumMidiPitch,    rtNote.pitch);
        DocumentSchema::loadNumber(note.midiVelocity, NodeInfo::silentMidiVelocity, NodeInfo::maximumMidiVelocity, rtNote.velocity);
        DocumentSchema::loadNumber(note.midiDuration, shortestDurationMs,           longestDurationMs,             rtNote.duration);
        DocumentSchema::loadNumber(note.midiChannel,  NodeInfo::minimumMidiChannel, NodeInfo::maximumMidiChannel,  rtNote.midiChannel);

        rtNode.notes.push_back(std::move(rtNote));
    }
}

void RTGraphConverter::fillTraversalFlag(const juce::ValueTree& nodeValueTree, GraphSnapshot::Node& rtNode) const
{
    const NodeProperties flag(nodeValueTree);

    const int flagValue    = flag.traversalFlagValue;
    const int flagInstance = flag.traversalInstance;

    juce::ValueTree flagChildren = JuceKit::CanvasTree::arrowsOf(nodeValueTree);

    if (flagValue == 0) {
        return;
    }

    rtNode.flag.traversal        = graphState.traversals.settingsFor({ std::abs(flagValue), flagInstance });
    rtNode.flag.removesTraversal = flagValue < 0;

    if (flagChildren.getNumChildren() > 0) {
        rtNode.flag.targetId = NodeInfo::Id { JuceKit::CanvasTree::idOf(flagChildren.getChild(0)) };
    }
    else if (!rtNode.flag.removesTraversal) {
        rtNode.flag.targetId = rtNode.parentId;
    }
}

GraphSnapshot::Node RTGraphConverter::makeRTNode(const juce::ValueTree& nodeValueTree, NodeInfo::Id nodeId) const
{
    const NodeProperties properties(nodeValueTree);

    const juce::String ornamentUid = properties.ornamentUid;

    juce::ValueTree ornament = ornamentLibraries.findOrnament(ornamentUid);

    GraphSnapshot::Node rtNode;

    rtNode.graphID  = NodeInfo::Id { properties.rootNodeId.get() };
    rtNode.nodeID   = nodeId;
    rtNode.nodeType = GraphState::kindOf(nodeValueTree);

    fillPlaybackSettings(properties, rtNode);

    fillTraversals(nodeValueTree, rtNode);

    fillDurationMap(nodeValueTree, rtNode);

    fillEncapsulation(nodeValueTree, rtNode);

    fillNotes(nodeValueTree, rtNode);

    if (OrnamentFigure::isComplete(ornament)) {
        rtNode.ornament = OrnamentFigure::steps(ornament.getChildWithName(ValueTreeIdentifiers::OrnamentFigure));
    }

    return rtNode;
}

void RTGraphConverter::collectDisabledTraversals(const juce::ValueTree& owner, std::vector<TraversalInfo::Key>& disabledKeys)
{
    juce::ValueTree disabledTraversals = owner.getChildWithName(ValueTreeIdentifiers::DisabledTraversalIds);

    if (!disabledTraversals.isValid()) {
        return;
    }

    for (int i = 0; i < disabledTraversals.getNumChildren(); i++) {
        const TraversalReferenceProperties entry(disabledTraversals.getChild(i));

        disabledKeys.push_back({ entry.traversalId, entry.traversalInstance });
    }
}

void RTGraphConverter::classifyRootConnection(const juce::ValueTree& parentValueTree,
                                            const juce::ValueTree& childIdTree,
                                            const juce::ValueTree& childValueTree,
                                            GraphSnapshot::Connection& connection)
{
    const NodeProperties parentProperties(parentValueTree);

    const ArrowProperties arrow(childIdTree);

    const int childId   = JuceKit::CanvasTree::idOf(childValueTree);
    const int arrowType = arrow.type;

    const bool isRootChild = childValueTree.getType() == ValueTreeIdentifiers::RootNodeData;
    const bool isOwnRoot   = parentProperties.rootNodeId == childId;
    const bool isOtherRoot = isRootChild && ! isOwnRoot;

    const bool isTraversalArrow     = arrowType == static_cast<int>(ArrowInfo::Type::Traversal);
    const bool isCrossRootTreeArrow = arrowType == static_cast<int>(ArrowInfo::Type::CrossRootTree);
    const bool isNodeArrow          = arrowType == static_cast<int>(ArrowInfo::Type::Node);

    connection.isTreeJump  = isOtherRoot && isTraversalArrow;
    connection.isCrossRoot = isOtherRoot && (isCrossRootTreeArrow || isNodeArrow);
}

GraphSnapshot::Connection& RTGraphConverter::connectionFor(GraphSnapshot::Node& node, NodeInfo::Id childId)
{
    for (GraphSnapshot::Connection& connection : node.connections) {
        if (connection.childId == childId) {
            return connection;
        }
    }

    node.connections.emplace_back();

    node.connections.back().childId = childId;

    return node.connections.back();
}

double RTGraphConverter::durationTo(const juce::ValueTree& arrowTree, const juce::ValueTree& fromNode, const juce::ValueTree& toNode)
{
    const juce::Point<int> length = JuceKit::CanvasTree::positionOf(toNode) - JuceKit::CanvasTree::positionOf(fromNode);

    const ArrowInfo::Settings arrowSettings = ArrowBindingOps::getArrowInfo(arrowTree);

    return ArrowInfo::Settings::durationFromDelta(arrowSettings, length.x, length.y);
}

GraphSnapshot::NodeMap RTGraphConverter::freezeNodes(NodeBuildMap& source)
{
    GraphSnapshot::NodeMap frozen;

    frozen.sortedById.reserve(source.size());

    for (auto& [nodeId, node] : source) {
        frozen.sortedById.push_back(std::make_shared<const GraphSnapshot::Node>(std::move(node)));
    }

    std::ranges::sort(frozen.sortedById, {}, GraphSnapshot::NodeMap::idOf);

    return frozen;
}
