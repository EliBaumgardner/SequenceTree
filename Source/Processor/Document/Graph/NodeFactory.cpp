module SequenceTree.Processor;

NodeFactory::NodeFactory(GraphState& state, JuceKit::Edit edit)
    : state(state),
      edit (edit)
{
}

void NodeFactory::createRootNode(const NodeInfo::Position& nodePosition)
{
    const juce::ValueTree rootNodeValueTree = state.addRootNode(edit);
    const int             rootId            = JuceKit::CanvasTree::idOf(rootNodeValueTree);

    state.setNodePosition(rootNodeValueTree, nodePosition, edit);

    setDefaultNodeNote(rootId);

    setDefaultTraversal(rootId);
}

void NodeFactory::createDanglingArrow(juce::ValueTree nodeTree, const juce::Point<int>& tipOffset, ArrowInfo::Settings arrowInfo)
{
    juce::ValueTree arrowTree(JuceKit::CanvasIdentifiers::DanglingArrow);

    ArrowProperties arrowProperties(arrowTree);

    if (!nodeTree.isValid()) {
        return;
    }

    JuceKit::CanvasTree::setTip(arrowTree, tipOffset, edit);

    DocumentSchema::fillMissing(arrowProperties.countLimit, edit);

    ArrowBindingOps::setArrowInfo(arrowTree, arrowInfo, edit);

    JuceKit::CanvasTree::addDanglingArrow(nodeTree, arrowTree, edit);
}

void NodeFactory::setDanglingArrowTip(juce::ValueTree arrowTree, const juce::Point<int>& tipOffset)
{
    if (!arrowTree.isValid()) {
        return;
    }

    ArrowProperties arrowProperties(arrowTree);

    JuceKit::CanvasTree::setTip(arrowTree, tipOffset, edit);

    arrowProperties.durationOverride.setValue(ArrowInfo::noDurationOverride, edit);
}

void NodeFactory::destroyDanglingArrow(juce::ValueTree arrowTree)
{
    juce::ValueTree arrowList = arrowTree.getParent();

    if (arrowList.isValid()) {
        arrowList.removeChild(arrowTree, edit);
    }
}

void NodeFactory::applyArrowInfo(int parentNodeId, int childNodeId, ArrowInfo::Settings arrowInfo, ArrowInfo::Type rootConnectionType)
{
    const bool            connectsToOtherRoot  = state.connectsToOtherTreeRoot(parentNodeId, childNodeId);
    const bool            ownedByTraversalFlag = state.nodeIndex.find(parentNodeId).getType() == ValueTreeIdentifiers::TraversalFlagData;
    const juce::ValueTree connection           = state.getConnection(parentNodeId, childNodeId);

    if (arrowInfo.type == ArrowInfo::Type::Traversal && ! connectsToOtherRoot) {
        arrowInfo.type = ArrowInfo::Type::Node;
    }

    if (connectsToOtherRoot && ! ownedByTraversalFlag && arrowInfo.type != ArrowInfo::Type::Traversal) {
        arrowInfo.type = rootConnectionType;
    }

    swapBindingsForAlternative(arrowInfo, connection);

    ArrowBindingOps::setArrowInfo(connection, arrowInfo, edit);

    state.arrows.syncPitchBindings(childNodeId, edit);
}

juce::ValueTree NodeFactory::create(NodeCreationMode mode, int parentNodeId, bool makeAlternative, const NodeInfo::Position& position)
{
    const NodeInfo::KindTraits& parentTraits = NodeInfo::kindTraits[GraphState::kindOf(state.nodeIndex.find(parentNodeId))];

    switch (mode)
    {
        case NodeCreationMode::Node:
        {
            if (makeAlternative) {
                return createNode(parentNodeId, ValueTreeIdentifiers::AlternativeNodeData, position);
            }

            return createNode(parentNodeId, ValueTreeIdentifiers::NodeData, position);
        }

        case NodeCreationMode::Modulator:
        {
            if (parentTraits.isModulator) {
                if (makeAlternative) {
                    return createModulatorNode(NodeInfo::Kind::AlternativeModulator, parentNodeId, position);
                }

                return createModulatorNode(NodeInfo::Kind::Modulator, parentNodeId, position);
            }

            return createModulatorNode(NodeInfo::Kind::ModulatorRoot, parentNodeId, position);
        }

        case NodeCreationMode::TraversalFlag:
        {
            return createTraversalFlagNode(parentNodeId, position);
        }
    }

    return {};
}

juce::ValueTree NodeFactory::createNode(int parentNodeId, const juce::Identifier& nodeType, const NodeInfo::Position& nodePosition)
{
    const juce::ValueTree childNodeValueTree = state.addChildNode(parentNodeId, nodeType, edit);
    const int             nodeId             = JuceKit::CanvasTree::idOf(childNodeValueTree);

    state.setNodePosition(childNodeValueTree, nodePosition, edit);

    inheritFromParent(parentNodeId, nodeId, childNodeValueTree);

    return childNodeValueTree;
}

juce::ValueTree NodeFactory::createTraversalFlagNode(int parentNodeId, const NodeInfo::Position& nodePosition)
{
    const juce::ValueTree childNodeValueTree = state.addTraversalFlagNode(parentNodeId, edit);

    state.setNodePosition(childNodeValueTree, nodePosition, edit);

    return childNodeValueTree;
}

juce::ValueTree NodeFactory::createEncapsulator(std::span<const int> memberNodeIds)
{
    const int       encapsulatorLabel     = state.encapsulation.unusedLabel();
    juce::ValueTree encapsulatorValueTree = state.encapsulation.create(memberNodeIds, edit);

    if (! encapsulatorValueTree.isValid()) {
        return encapsulatorValueTree;
    }

    NodeProperties encapsulatorProperties(encapsulatorValueTree);

    encapsulatorProperties.encapsulatorLabel.setValue(encapsulatorLabel, edit);

    const NodeInfo::Position memberPosition = state.getNodePosition(memberNodeIds.front());

    state.setNodePosition(encapsulatorValueTree, memberPosition, edit);

    return encapsulatorValueTree;
}

juce::ValueTree NodeFactory::createModulatorNode(NodeInfo::Kind kind, int parentNodeId, const NodeInfo::Position& nodePosition)
{
    const juce::ValueTree modulatorValueTree = state.addModulator(parentNodeId, kind, edit);

    state.setNodePosition(modulatorValueTree, nodePosition, edit);

    return modulatorValueTree;
}

void NodeFactory::setDefaultNodeNote(int nodeId)
{
    NodeInfo::Note note;

    note.pitch       = NodeInfo::defaultMidiPitch;
    note.velocity    = NodeInfo::defaultMidiVelocity;
    note.duration    = NodeInfo::defaultNoteDurationMs;
    note.midiChannel = NodeInfo::minimumMidiChannel;

    state.addMidiNote(nodeId, note, edit);
}

void NodeFactory::setDefaultTraversal(int nodeId)
{
    const juce::ValueTree rootNodeValueTree    = state.nodeIndex.find(nodeId);
    const int             traversalInstance    = state.traversals.unusedInstance(TraversalState::defaultTraversalId);
    juce::ValueTree       traversalChildrenIds = rootNodeValueTree.getChildWithName(ValueTreeIdentifiers::TraversalChildrenIds);
    juce::ValueTree       traversalId          { ValueTreeIdentifiers::TraversalId };

    TraversalReferenceProperties reference(traversalId);

    state.traversals.addTraversalData(TraversalState::defaultTraversalId, edit);

    reference.traversalId      .setValue(TraversalState::defaultTraversalId, edit);
    reference.traversalInstance.setValue(traversalInstance,                  edit);

    traversalChildrenIds.addChild(traversalId, -1, edit);
}

void NodeFactory::inheritFromParent(int parentNodeId, int newNodeId, juce::ValueTree newNode)
{
    const juce::ValueTree  parentNode         = state.nodeIndex.find(parentNodeId);
    const juce::ValueTree  parentMidi         = parentNode.getChildWithName(ValueTreeIdentifiers::MidiNotesData);
    juce::ValueTree        newMidi            = newNode.getChildWithName(ValueTreeIdentifiers::MidiNotesData);

    const NodeInfo::KindTraits& parentTraits = NodeInfo::kindTraits[GraphState::kindOf(parentNode)];

    if (!parentNode.isValid() || !parentTraits.playsNotes) {
        setDefaultNodeNote(newNodeId);

        return;
    }

    DocumentSchema::inheritValues(parentNode, newNode, edit);

    if (!parentMidi.isValid() || parentMidi.getNumChildren() == 0) {
        setDefaultNodeNote(newNodeId);

        return;
    }

    for (int noteIndex = 0; noteIndex < parentMidi.getNumChildren(); ++noteIndex) {
        newMidi.addChild(parentMidi.getChild(noteIndex).createCopy(), -1, edit);
    }
}

void NodeFactory::swapBindingsForAlternative(ArrowInfo::Settings& arrowInfo, const juce::ValueTree& newArrow) const
{
    const int targetId = JuceKit::CanvasTree::idOf(newArrow);

    const NodeInfo::KindTraits& targetTraits = NodeInfo::kindTraits[GraphState::kindOf(state.nodeIndex.find(targetId))];

    if (targetTraits.isAlternative) {
        std::swap(arrowInfo.xBinding,    arrowInfo.yBinding);
        std::swap(arrowInfo.xMillisecondsPerSpace, arrowInfo.yMillisecondsPerSpace);
        std::swap(arrowInfo.xSemitonesPerSpace,    arrowInfo.ySemitonesPerSpace);

        if (arrowInfo.xBinding == ArrowInfo::Binding::PitchBind) {
            arrowInfo.xBinding = ArrowInfo::Binding::NoBind;
        }

        if (arrowInfo.yBinding == ArrowInfo::Binding::PitchBind) {
            arrowInfo.yBinding = ArrowInfo::Binding::NoBind;
        }
    }
}
