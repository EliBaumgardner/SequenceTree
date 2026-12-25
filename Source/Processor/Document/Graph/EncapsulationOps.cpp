module SequenceTree.Processor;

import "JuceKit/JuceProcessor.h";

juce::ValueTree EncapsulationOps::create(std::span<const int> memberNodeIds, JuceKit::Edit edit)
{
    std::unordered_set<int> members;

    if (memberNodeIds.empty()) {
        return {};
    }

    for (const int id : memberNodeIds) {
        const auto node = graphState.nodeIndex.find(id);

        if (!node.isValid() || !members.insert(id).second || !NodeProperties(node).encapsulatorId.isUsingDefault()) {
            return {};
        }
    }

    const juce::ValueTree firstMember = graphState.nodeIndex.find(memberNodeIds.front());

    jassert(firstMember.isValid());

    const int encapsulatorId = graphState.nodeIndex.allocateId();

    juce::ValueTree encapsulator    {ValueTreeIdentifiers::EncapsulatorData};
    juce::ValueTree encapsulatedIds {ValueTreeIdentifiers::EncapsulatedIds};

    NodeProperties encapsulatorProperties(encapsulator);

    const NodeProperties firstMemberProperties(firstMember);

    for (const int memberNodeId : memberNodeIds) {
        juce::ValueTree memberId {ValueTreeIdentifiers::NodeId};

        NodeProperties memberProperties(graphState.nodeIndex.find(memberNodeId));

        JuceKit::CanvasTree::setId(memberId, memberNodeId, edit);

        encapsulatedIds.addChild(memberId, -1, edit);

        memberProperties.encapsulatorId.setValue(encapsulatorId, edit);
    }

    encapsulator.addChild(encapsulatedIds, -1, edit);

    encapsulatorProperties.rootNodeId.setValue(firstMemberProperties.rootNodeId, edit);

    JuceKit::CanvasTree::setId(encapsulator, encapsulatorId, edit);

    graphState.nodeMap.addChild(encapsulator, -1, edit);

    return encapsulator;
}

void EncapsulationOps::dissolve(int encapsulatorId, JuceKit::Edit edit)
{
    juce::ValueTree encapsulator = graphState.nodeIndex.find(encapsulatorId);

    if (! encapsulator.isValid()) {
        return;
    }

    for (const int memberNodeId : memberIds(encapsulatorId)) {
        juce::ValueTree member = graphState.nodeIndex.find(memberNodeId);

        NodeProperties memberProperties(member);

        if (member.isValid()) {
            memberProperties.encapsulatorId.resetToDefault(edit);
        }
    }

    graphState.nodeMap.removeChild(encapsulator, edit);
}

void EncapsulationOps::removeGroup(int encapsulatorId, JuceKit::Edit edit)
{
    for (const int memberNodeId : memberIds(encapsulatorId)) {
        if (graphState.nodeIndex.find(memberNodeId).isValid()) {
            graphState.removeNode(memberNodeId, edit);
        }
    }

    dissolve(encapsulatorId, edit);
}

void EncapsulationOps::insertNodeAfter(int nodeId, int siblingNodeId, JuceKit::Edit edit)
{
    juce::ValueTree node = graphState.nodeIndex.find(nodeId);

    NodeProperties properties(node);

    const NodeProperties siblingProperties(graphState.nodeIndex.find(siblingNodeId));

    const int encapsulatorId = siblingProperties.encapsulatorId;

    juce::ValueTree encapsulatedIds =
        graphState.nodeIndex.find(encapsulatorId).getChildWithName(ValueTreeIdentifiers::EncapsulatedIds);

    if (!node.isValid() || !encapsulatedIds.isValid() || !properties.encapsulatorId.isUsingDefault()) {
        return;
    }

    const juce::ValueTree siblingId = JuceKit::CanvasTree::withId(encapsulatedIds, siblingNodeId);

    if (! siblingId.isValid() || JuceKit::CanvasTree::withId(encapsulatedIds, nodeId).isValid()) {
        return;
    }

    juce::ValueTree memberId {ValueTreeIdentifiers::NodeId};
    JuceKit::CanvasTree::setId(memberId, nodeId, edit);

    const int memberIndex = encapsulatedIds.indexOf(siblingId) + 1;

    encapsulatedIds.addChild(memberId, memberIndex, edit);

    properties.encapsulatorId.setValue(encapsulatorId, edit);
}

void EncapsulationOps::removeMember(int nodeId, int encapsulatorId, JuceKit::Edit edit)
{
    juce::ValueTree encapsulatedIds = graphState.nodeIndex.find(encapsulatorId).getChildWithName(ValueTreeIdentifiers::EncapsulatedIds);

    if (! encapsulatedIds.isValid()) {
        return;
    }

    encapsulatedIds.removeChild(JuceKit::CanvasTree::withId(encapsulatedIds, nodeId), edit);

    if (encapsulatedIds.getNumChildren() == 0) {
        dissolve(encapsulatorId, edit);
    }
}

std::vector<int> EncapsulationOps::memberIds(int encapsulatorId) const
{
    const juce::ValueTree encapsulator = graphState.nodeIndex.find(encapsulatorId);

    return JuceKit::CanvasTree::idsIn(encapsulator.getChildWithName(ValueTreeIdentifiers::EncapsulatedIds));
}

int EncapsulationOps::unusedLabel() const
{
    std::unordered_set<int> usedLabels;

    for (int i = 0; i < graphState.nodeMap.getNumChildren(); ++i) {
        const juce::ValueTree existing = graphState.nodeMap.getChild(i);

        if (existing.getType() == ValueTreeIdentifiers::EncapsulatorData) {
            const NodeProperties properties(existing);

            const int usedLabel = properties.encapsulatorLabel;

            usedLabels.insert(usedLabel);
        }
    }

    int encapsulatorLabel = 0;

    while (usedLabels.count(encapsulatorLabel) > 0) {
        encapsulatorLabel = encapsulatorLabel + 1;
    }

    return encapsulatorLabel;
}
