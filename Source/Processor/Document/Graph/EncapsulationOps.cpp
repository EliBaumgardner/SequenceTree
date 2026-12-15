#include "EncapsulationOps.h"
#include "GraphState.h"
#include "Processor/Document/Schema/TypedProperties.h"
#include "Processor/Document/Schema/ValueTreeIdentifiers.h"
#include <ArsNovaUI/Canvas/CanvasIdentifiers.h>

#include <unordered_set>

juce::ValueTree EncapsulationOps::create(std::span<const int> memberNodeIds, juce::UndoManager* undoManager)
{
    std::unordered_set<int> members;

    if (memberNodeIds.empty()) {
        return {};
    }

    for (const int id : memberNodeIds) {
        const auto node = graphState.getNode(id);

        if (!node.isValid() || !members.insert(id).second || !NodeProperties(node).encapsulatorId.isUsingDefault()) {
            return {};
        }
    }

    const juce::ValueTree firstMember = graphState.getNode(memberNodeIds.front());

    jassert(firstMember.isValid());

    const int encapsulatorId = graphState.allocateNodeId();

    juce::ValueTree encapsulator    {ValueTreeIdentifiers::EncapsulatorData};
    juce::ValueTree encapsulatedIds {ValueTreeIdentifiers::EncapsulatedIds};

    NodeProperties encapsulatorProperties(encapsulator);

    const NodeProperties firstMemberProperties(firstMember);

    for (const int memberNodeId : memberNodeIds) {
        juce::ValueTree memberId {ValueTreeIdentifiers::NodeId};

        NodeProperties memberProperties(graphState.getNode(memberNodeId));

        memberId.setProperty(ArsNovaUI::CanvasIdentifiers::Id, memberNodeId, undoManager);

        encapsulatedIds.addChild(memberId, -1, undoManager);

        memberProperties.encapsulatorId.setValue(encapsulatorId, undoManager);
    }

    encapsulator.addChild(encapsulatedIds, -1, undoManager);

    encapsulatorProperties.rootNodeId.setValue(firstMemberProperties.rootNodeId, undoManager);

    encapsulator.setProperty(ArsNovaUI::CanvasIdentifiers::Id, encapsulatorId, undoManager);

    graphState.nodeMap.addChild(encapsulator, -1, undoManager);

    return encapsulator;
}

void EncapsulationOps::dissolve(int encapsulatorId, juce::UndoManager* undoManager)
{
    juce::ValueTree encapsulator = graphState.getNode(encapsulatorId);

    if (! encapsulator.isValid()) {
        return;
    }

    for (const int memberNodeId : memberIds(encapsulatorId)) {
        juce::ValueTree member = graphState.getNode(memberNodeId);

        NodeProperties memberProperties(member);

        if (member.isValid()) {
            memberProperties.encapsulatorId.resetToDefault(undoManager);
        }
    }

    graphState.nodeMap.removeChild(encapsulator, undoManager);
}

void EncapsulationOps::removeGroup(int encapsulatorId, juce::UndoManager* undoManager)
{
    for (const int memberNodeId : memberIds(encapsulatorId)) {
        if (graphState.getNode(memberNodeId).isValid()) {
            graphState.removeNode(memberNodeId, undoManager);
        }
    }

    dissolve(encapsulatorId, undoManager);
}

void EncapsulationOps::insertNodeAfter(int nodeId, int siblingNodeId, juce::UndoManager* undoManager)
{
    juce::ValueTree node = graphState.getNode(nodeId);

    NodeProperties properties(node);

    const NodeProperties siblingProperties(graphState.getNode(siblingNodeId));

    const int encapsulatorId = siblingProperties.encapsulatorId;

    juce::ValueTree encapsulatedIds =
        graphState.getNode(encapsulatorId).getChildWithName(ValueTreeIdentifiers::EncapsulatedIds);

    if (!node.isValid() || !encapsulatedIds.isValid() || !properties.encapsulatorId.isUsingDefault()) {
        return;
    }

    const juce::ValueTree siblingId = encapsulatedIds.getChildWithProperty(ArsNovaUI::CanvasIdentifiers::Id, siblingNodeId);

    if (! siblingId.isValid() || encapsulatedIds.getChildWithProperty(ArsNovaUI::CanvasIdentifiers::Id, nodeId).isValid()) {
        return;
    }

    juce::ValueTree memberId {ValueTreeIdentifiers::NodeId};
    memberId.setProperty(ArsNovaUI::CanvasIdentifiers::Id, nodeId, undoManager);

    const int memberIndex = encapsulatedIds.indexOf(siblingId) + 1;

    encapsulatedIds.addChild(memberId, memberIndex, undoManager);

    properties.encapsulatorId.setValue(encapsulatorId, undoManager);
}

void EncapsulationOps::removeMember(int nodeId, int encapsulatorId, juce::UndoManager* undoManager)
{
    juce::ValueTree encapsulatedIds = graphState.getNode(encapsulatorId).getChildWithName(ValueTreeIdentifiers::EncapsulatedIds);

    if (! encapsulatedIds.isValid()) {
        return;
    }

    encapsulatedIds.removeChild(encapsulatedIds.getChildWithProperty(ArsNovaUI::CanvasIdentifiers::Id, nodeId), undoManager);

    if (encapsulatedIds.getNumChildren() == 0) {
        dissolve(encapsulatorId, undoManager);
    }
}

std::vector<int> EncapsulationOps::memberIds(int encapsulatorId) const
{
    const juce::ValueTree encapsulatedIds =
        graphState.getNode(encapsulatorId).getChildWithName(ValueTreeIdentifiers::EncapsulatedIds);

    std::vector<int> memberNodeIds;

    for (int i = 0; i < encapsulatedIds.getNumChildren(); ++i) {
        memberNodeIds.push_back(encapsulatedIds.getChild(i).getProperty(ArsNovaUI::CanvasIdentifiers::Id));
    }

    return memberNodeIds;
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
