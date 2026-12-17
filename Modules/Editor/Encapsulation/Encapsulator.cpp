module;

#include <juce_graphics/juce_graphics.h>

#include <cstddef>
#include <map>
#include <memory>
#include <set>
#include <utility>
#include <vector>

module SequenceTree.Editor;

import SequenceTree.Core;
import SequenceTree.Interface;
import SequenceTree.Processor;

Encapsulator::Encapsulator(juce::UndoManager& undoManager, GraphState& graphState, ArsNovaUI::NodeManager& nodeManager, EncapsulationView& view)
    : Node       (undoManager),
      graphState (graphState),
      nodeManager(nodeManager),
      view       (view)
{
    hasInnerRim = true;

    setTooltip("Group");

    countEditor       .setVisible(false);
    switchCountEditor .setVisible(false);
    subLoopLimitEditor.setVisible(false);
}

void Encapsulator::bindToTree()
{
    memberNodeIds.clear();

    firstMemberValueTree = {};

    memberNodeIds = graphState.encapsulation.memberIds(nodeValueTree.getProperty(ArsNovaUI::CanvasIdentifiers::Id));

    if (! memberNodeIds.empty()) {
        firstMemberValueTree = graphState.getNode(memberNodeIds.front());
    }

    const bool hasFirstMember = firstMemberValueTree.isValid();

    const NodeInfo::Kind firstMemberKind = GraphState::kindOf(firstMemberValueTree);

    const bool firstMemberIsAlternative = NodeInfo::kindTraits[firstMemberKind].isAlternative;

    juce::Identifier subLoopProperty = ValueTreeIdentifiers::SubLoopCountLimit;

    countEditor       .setVisible(hasFirstMember);
    switchCountEditor .setVisible(hasFirstMember);
    subLoopLimitEditor.setVisible(hasFirstMember && ! firstMemberIsAlternative);

    if (! hasFirstMember) {
        return;
    }

    if (firstMemberKind == NodeInfo::Kind::Root) {
        subLoopProperty = ValueTreeIdentifiers::LoopLimit;
    }

    countEditor       .bindEditor(firstMemberValueTree, ValueTreeIdentifiers::CountLimit);
    switchCountEditor .bindEditor(firstMemberValueTree, ValueTreeIdentifiers::SwitchCountLimit);
    subLoopLimitEditor.bindEditor(firstMemberValueTree, subLoopProperty);

    countEditor       .repaint();
    switchCountEditor .repaint();
    subLoopLimitEditor.repaint();
}

void Encapsulator::bindValueEditorForMode()
{
    nodeValueEditor.setFormat(std::make_unique<ArsNovaUI::GreekLetterFormat>());

    nodeValueEditor.editable = false;

    nodeValueEditor.bindEditor(nodeValueTree, ValueTreeIdentifiers::EncapsulatorLabel);
    nodeValueEditor.setTooltip("Group label");
}

void Encapsulator::lookAndFeelChanged()
{
    Node::lookAndFeelChanged();

    view.recolourGroup(*this);
}

void Encapsulator::syncHighlightsFromMembers()
{
    std::map<int, juce::Colour> memberHighlights;
    std::vector<int>            endedRunIds;

    for (const int memberNodeId : memberNodeIds) {
        Node* const member = static_cast<Node*>(nodeManager.find(memberNodeId));

        if (member == nullptr) {
            continue;
        }

        for (const auto& highlight : member->activeHighlights) {
            memberHighlights[highlight.first] = highlight.second;
        }
    }

    for (const auto& highlight : activeHighlights) {
        if (memberHighlights.count(highlight.first) == 0) {
            endedRunIds.push_back(highlight.first);
        }
    }

    for (const int endedRunId : endedRunIds) {
        setHighlightVisual(endedRunId, false, juce::Colours::white);
    }

    for (const auto& highlight : memberHighlights) {
        const bool isAlreadyShown = activeHighlights.count(highlight.first) > 0
                                 && pendingHighlightOffIds.count(highlight.first) == 0;

        if (isAlreadyShown) {
            continue;
        }

        setHighlightVisual(highlight.first, true, highlight.second);
    }
}
