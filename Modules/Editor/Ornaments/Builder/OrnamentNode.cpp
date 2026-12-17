module;

#include <cstddef>
#include <memory>
#include <utility>

module SequenceTree.Editor;

import SequenceTree.Core;
import SequenceTree.Interface;
import SequenceTree.Processor;

import :OrnamentNode;

OrnamentNode::OrnamentNode(juce::UndoManager& undoManager)
    : Node          (undoManager),
      velocityEditor(undoManager)
{
    auto velocityFormat = std::make_unique<ArsNovaUI::NumberFormat>(1, OrnamentFigure::maximumVelocityPercent);

    velocityFormat->suffix = "%";

    velocityEditor.backdrop = ArsNovaUI::ValueEditor::Backdrop::Badge;

    velocityEditor.setFormat(std::move(velocityFormat));
    velocityEditor.setTooltip("Velocity");
    velocityEditor.setInterceptsMouseClicks(false, true);

    setTooltip("Ornament node");

    addAndMakeVisible(velocityEditor);
}

void OrnamentNode::resized()
{
    Node::resized();

    velocityEditor.setBounds(countEditor.getBounds());
}

void OrnamentNode::bindToTree()
{
    countEditor.setVisible(false);
    switchCountEditor.setVisible(false);
    subLoopLimitEditor.setVisible(false);

    velocityEditor.bindEditor(nodeValueTree, ValueTreeIdentifiers::OrnamentVelocity);
}

void OrnamentNode::bindValueEditorForMode()
{
    auto offsetFormat = std::make_unique<ArsNovaUI::NumberFormat>(-OrnamentFigure::maximumOffset, OrnamentFigure::maximumOffset);

    offsetFormat->showsPositiveSign = true;

    nodeValueEditor.editable = true;

    nodeValueEditor.setFormat(std::move(offsetFormat));
    nodeValueEditor.bindEditor(nodeValueTree, ValueTreeIdentifiers::OrnamentOffset);
    nodeValueEditor.setTooltip("Pitch Offset");
}

void OrnamentNode::respondToClick(juce::Point<int> localPoint)
{
    if (velocityEditor.getBounds().contains(localPoint)) {
        velocityEditor.beginEditing();

        return;
    }

    Node::respondToClick(localPoint);
}
