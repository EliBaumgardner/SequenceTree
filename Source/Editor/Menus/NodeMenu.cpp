#include "NodeMenu.h"
#include "Processor/Document/Graph/GraphState.h"
#include "Processor/Document/ValueTreeIdentifiers.h"
#include "Editor/Canvas/NodeCanvas.h"
#include <ArsNovaUI/Theme/CustomLookAndFeel.h>
#include "Editor/Nodes/Node.h"

NodeMenu::NodeMenu(NodeCanvas& nodeCanvas, GraphState& graphState, juce::ValueTree colourPresets, juce::UndoManager& undoManager)
    : graphState    (graphState),
      undoManager   (undoManager),
      nodeManager   (nodeCanvas.nodeManager),
      colourSelector(colourPresets, undoManager)
{
    configureMenuControls();

    for (const LabeledRow& row : labeledRows) {
        addChildComponent(row.field);
    }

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
    ArsNovaUI::CustomLookAndFeel& lookAndFeel = ArsNovaUI::CustomLookAndFeel::get(*this);

    const int spacing = juce::roundToInt(ArsNovaUI::Theme::barHeight * ArsNovaUI::Theme::menuSpacingRatio);

    if (selectedNodeId >= 0) {
        lookAndFeel.drawPane(graphics, getLocalBounds().toFloat());

        graphics.setColour(lookAndFeel.borderColour);

        for (const LabeledRow& row : labeledRows) {
            if (! row.field.isVisible()) {
                continue;
            }

            const juce::Rectangle<float> fieldBounds = row.field.getBounds().toFloat();

            const float dividerY = fieldBounds.getY() - spacing * 0.5f;

            const juce::Rectangle<float> divider = fieldBounds.withY(dividerY).withHeight(ArsNovaUI::Theme::borderThickness);

            graphics.fillRect(divider);
        }

        return;
    }

    graphics.setColour(lookAndFeel.mutedTextColour);
    graphics.setFont(lookAndFeel.font(ArsNovaUI::Theme::FontStyle::Regular, ArsNovaUI::Theme::textHeight));
    graphics.drawFittedText("Left click a node to edit it", getLocalBounds().reduced(spacing), juce::Justification::centred, 2);
}

void NodeMenu::resized()
{
    const float textHeight = ArsNovaUI::Theme::textHeight;

    const juce::Font textFont = ArsNovaUI::CustomLookAndFeel::get(*this).font(ArsNovaUI::Theme::FontStyle::Regular, textHeight);

    const juce::String widestValue = juce::String(NodeInfo::maximumMidiPitch);

    const int barHeight      = ArsNovaUI::Theme::barHeight;
    const int spacing        = juce::roundToInt(barHeight * ArsNovaUI::Theme::menuSpacingRatio);
    const int rowHeight      = juce::roundToInt(barHeight * ArsNovaUI::Theme::menuRowHeightRatio);

    const int valueWidth     = juce::GlyphArrangement::getStringWidthInt(textFont, widestValue) + juce::roundToInt(ArsNovaUI::Theme::fieldTextInset) * 2;
    const int availableWidth = getWidth() - spacing * 2;

    int labelTextWidth = juce::GlyphArrangement::getStringWidthInt(textFont, colourLabel.getText());

    for (const LabeledRow& row : labeledRows) {
        const int rowLabelWidth = juce::GlyphArrangement::getStringWidthInt(textFont, row.labelText);

        labelTextWidth = juce::jmax(labelTextWidth, rowLabelWidth);
    }

    const int narrowestContent = labelTextWidth + valueWidth;
    const int contentWidth     = juce::jlimit(narrowestContent, ArsNovaUI::Theme::menuContentWidth, availableWidth);
    const int labelWidth       = juce::jmax(labelTextWidth, contentWidth / 3);

    auto bounds = getLocalBounds().reduced(spacing).withWidth(contentWidth);


    auto colourRowBounds = bounds.removeFromTop(rowHeight);

    colourLabel.setFont(textFont);
    colourLabel.setBounds(colourRowBounds.removeFromLeft(labelWidth));
    colourSelector.setBounds(colourRowBounds);

    bounds.removeFromTop(spacing);

    for (const auto& row : labeledRows) {
        row.field.label.setFont(textFont);
        row.field.editor.setFontHeight(textHeight);

        if (!row.field.isVisible()) {
            continue;
        }

        auto rowBounds = bounds.removeFromTop(rowHeight);

        row.field.labelWidth = labelWidth;

        row.field.setBounds(rowBounds);

        bounds.removeFromTop(spacing);
    }
}

int NodeMenu::narrowestHeight() const
{
    const int barHeight = ArsNovaUI::Theme::barHeight;
    const int spacing   = juce::roundToInt(barHeight * ArsNovaUI::Theme::menuSpacingRatio);
    const int rowHeight = juce::roundToInt(barHeight * ArsNovaUI::Theme::menuRowHeightRatio);
    const int rowCount  = static_cast<int>(labeledRows.size());

    return spacing * 2 + rowHeight + rowCount * (spacing + rowHeight);
}

void NodeMenu::configureMenuControls()
{
    colourLabel.setText("COL", juce::dontSendNotification);

    for (const LabeledRow& row : labeledRows) {
        auto format = std::make_unique<ArsNovaUI::NumberFormat>(row.minimum, row.maximum);

        format->prefix            = row.prefix;
        format->suffix            = row.suffix;
        row.field.editor.backdrop = ArsNovaUI::ValueEditor::Backdrop::None;
        row.field.editor.setFormat(std::move(format));

        row.field.label.setText(row.labelText, juce::dontSendNotification);
    }

    colourSelector.onColourPicked = [this](juce::Colour pickedColour) {
        if (selectedNodeId < 0) {
            return;
        }

        this->graphState.setNodeColour(selectedNodeId, pickedColour.toString(), &this->undoManager);
    };
}

void NodeMenu::nodeSelectionChanged(ArsNovaUI::CanvasNode* canvasNode, bool selected)
{
    Node* const node = static_cast<Node*>(canvasNode);

    if (selected && node != nullptr) {
        selectedNodeId        = node->nodeId;
        colourSelector.colour = node->nodeColour;

        colourLabel.setVisible(true);
        colourSelector.setVisible(true);

        bindToNode(node);
    }
    else {
        selectedNodeId = -1;

        colourLabel.setVisible(false);
        colourSelector.setVisible(false);

        for (const LabeledRow& row : labeledRows) {
            row.field.setVisible(false);
        }
    }

    resized();

    repaint();
}

void NodeMenu::bindToNode(const Node* node)
{
    const bool hasNodeTree = node->nodeValueTree.isValid();
    const bool hasMidiNote = node->midiNoteData.isValid();
    const bool hasSubLoop  = hasNodeTree && ! node->arrowPointsToParent;

    for (const LabeledRow& row : labeledRows) {
        juce::ValueTree boundTree = node->nodeValueTree;

        bool isShown = hasNodeTree;

        if (row.source == RowSource::SubLoop) {
            isShown = hasSubLoop;
        }

        if (row.source == RowSource::MidiNote) {
            boundTree = node->midiNoteData;
            isShown   = hasMidiNote;
        }

        if (isShown) {
            row.field.editor.bindEditor(boundTree, row.property);
        }

        row.field.setVisible(isShown);
    }
}
