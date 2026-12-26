module SequenceTree.Editor;

import :OrnamentNode;

OrnamentNode::OrnamentNode(juce::UndoManager& undoManager)
    : Node          (undoManager),
      velocityEditor(undoManager)
{
    const KitUI::NumberRange velocityRange { .minimum = OrnamentFigure::minimumVelocityPercent, .maximum = OrnamentFigure::maximumVelocityPercent, .suffix = "%" };

    velocityEditor.backdrop = KitUI::ValueEditor::Backdrop::Badge;

    velocityEditor.setFormat(std::make_unique<KitUI::NumberFormat>(velocityRange));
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
    const KitUI::NumberRange offsetRange { .minimum = OrnamentFigure::minimumOffset, .maximum = OrnamentFigure::maximumOffset, .showsPositiveSign = true };

    nodeValueEditor.editable = true;

    nodeValueEditor.setFormat(std::make_unique<KitUI::NumberFormat>(offsetRange));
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
