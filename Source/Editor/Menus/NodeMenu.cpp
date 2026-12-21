module SequenceTree.Editor;

import "Libraries/JuceInterface.h";
import SequenceTree.Core;
import SequenceTree.Processor;
import std;

NodeMenu::NodeMenu(KitUI::NodeManager& nodeManager, GraphState& graphState, juce::ValueTree colourPresets, juce::UndoManager& undoManager)
    : graphState     (graphState),
      undoManager    (undoManager),
      nodeManager    (nodeManager),
      colourSelector (colourPresets, undoManager),
      propertyEditors(undoManager)
{
    colourLabel.setText("COL", juce::dontSendNotification);

    colourSelector.onColourPicked = [this](juce::Colour pickedColour) {
        if (! selectedNodeId.has_value()) {
            return;
        }

        this->graphState.setNodeColour(*selectedNodeId, pickedColour.toString(), &this->undoManager);
    };

    addChildComponent(propertyEditors);
    addChildComponent(colourLabel);
    addChildComponent(colourSelector);

    nodeManager.nodeSelectedListeners.add(this);
}

NodeMenu::~NodeMenu()
{
    nodeManager.nodeSelectedListeners.remove(this);
}

void NodeMenu::paint(juce::Graphics& graphics)
{
    KitUI::CustomLookAndFeel& lookAndFeel = KitUI::CustomLookAndFeel::get(*this);

    const int spacing = juce::roundToInt(KitUI::Theme::barHeight * KitUI::Theme::menuSpacingRatio);

    if (selectedNodeId.has_value()) {
        lookAndFeel.drawPane(graphics, getLocalBounds().toFloat());

        return;
    }

    const auto font = lookAndFeel.font(KitUI::Theme::FontStyle::Regular, KitUI::Theme::textHeight);

    graphics.setColour(lookAndFeel.mutedTextColour);
    graphics.setFont(font);

    graphics.drawFittedText("Left click a node to edit it", getLocalBounds().reduced(spacing), juce::Justification::centred, 2);
}

void NodeMenu::resized()
{
    auto& lookAndFeel = KitUI::CustomLookAndFeel::get(*this);

    const juce::Font textFont = lookAndFeel.font(KitUI::Theme::FontStyle::Regular, KitUI::Theme::textHeight);

    const juce::String widestValue(NodeInfo::maximumMidiPitch);

    const int barHeight = KitUI::Theme::barHeight;
    const int spacing   = juce::roundToInt(barHeight * KitUI::Theme::menuSpacingRatio);
    const int rowHeight = juce::roundToInt(barHeight * KitUI::Theme::menuRowHeightRatio);

    const int colourWidth    = juce::GlyphArrangement::getStringWidthInt(textFont, colourLabel.getText());
    const int labelTextWidth = juce::jmax(colourWidth, propertyEditors.widestLabel(textFont));
    const int valueWidth     = juce::GlyphArrangement::getStringWidthInt(textFont, widestValue) + juce::roundToInt(KitUI::Theme::fieldTextInset) * 2;

    const int availableWidth   = getWidth() - spacing * 2;
    const int narrowestContent = labelTextWidth + valueWidth;
    const int contentWidth     = juce::jlimit(narrowestContent, KitUI::Theme::menuContentWidth, availableWidth);
    const int labelWidth       = juce::jmax(labelTextWidth, contentWidth / 3);

    auto bounds          = getLocalBounds().reduced(spacing).withWidth(contentWidth);
    auto colourRowBounds = bounds.removeFromTop(rowHeight);

    colourLabel.setFont(textFont);
    colourLabel.setBounds(colourRowBounds.removeFromLeft(labelWidth));
    colourSelector.setBounds(colourRowBounds);
    propertyEditors.setBounds(bounds);

    propertyEditors.layoutRows(textFont, labelWidth, rowHeight, spacing);
}

int NodeMenu::narrowestHeight() const
{
    const int barHeight = KitUI::Theme::barHeight;
    const int spacing   = juce::roundToInt(barHeight * KitUI::Theme::menuSpacingRatio);
    const int rowHeight = juce::roundToInt(barHeight * KitUI::Theme::menuRowHeightRatio);

    return spacing * 2 + rowHeight + NodePropertyEditors::rowCount * (spacing + rowHeight);
}

void NodeMenu::nodeSelectionChanged(KitUI::CanvasNode* canvasNode, bool selected)
{
    const auto* node = static_cast<const Node*>(canvasNode);

    const bool hasSelection = selected && node != nullptr;

    if (hasSelection) {
        selectedNodeId        = node->nodeId;
        colourSelector.colour = node->nodeColour;

        propertyEditors.showNode(*node);
    }
    else {
        selectedNodeId.reset();
    }

    colourLabel.setVisible(hasSelection);
    colourSelector.setVisible(hasSelection);
    propertyEditors.setVisible(hasSelection);

    resized();

    repaint();
}
