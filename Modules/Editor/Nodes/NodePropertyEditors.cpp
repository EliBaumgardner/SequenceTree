module;

#include <cstddef>
#include <memory>
#include <utility>

module SequenceTree.Editor;

import SequenceTree.Core;
import SequenceTree.Interface;
import SequenceTree.Processor;

NodePropertyEditors::NodePropertyEditors(juce::UndoManager& undo)
    : undoManager(undo)
{
    setInterceptsMouseClicks(false, true);

    for (auto& row : rows) {
        auto format = std::make_unique<ArsNovaUI::NumberFormat>(row.minimum, row.maximum);

        format->prefix            = row.prefix;
        format->suffix            = row.suffix;
        row.field.editor.backdrop = ArsNovaUI::ValueEditor::Backdrop::None;

        row.field.editor.setFormat(std::move(format));

        row.field.label.setText(row.labelText, juce::dontSendNotification);

        addChildComponent(row.field);
    }
}

void NodePropertyEditors::paint(juce::Graphics& graphics)
{
    auto& lookAndFeel = ArsNovaUI::CustomLookAndFeel::get(*this);

    const int spacing = juce::roundToInt(ArsNovaUI::Theme::barHeight * ArsNovaUI::Theme::menuSpacingRatio);

    graphics.setColour(lookAndFeel.borderColour);

    for (const auto& row : rows) {
        if (!row.field.isVisible()) {
            continue;
        }

        const auto fieldBounds = row.field.getBounds().toFloat();

        const float dividerY = fieldBounds.getY() - spacing * 0.5f;

        const auto divider = fieldBounds.withY(dividerY).withHeight(ArsNovaUI::Theme::borderThickness);

        graphics.fillRect(divider);
    }
}

void NodePropertyEditors::showNode(const Node& node)
{
    const bool hasNodeTree = node.nodeValueTree.isValid();
    const bool hasMidiNote = node.midiNoteData.isValid();
    const bool hasSubLoop  = hasNodeTree && ! node.arrowPointsToParent;

    for (auto& row : rows) {
        juce::ValueTree boundTree = node.nodeValueTree;

        bool isShown = hasNodeTree;

        if (row.source == RowSource::SubLoop) {
            isShown = hasSubLoop;
        }

        if (row.source == RowSource::MidiNote) {
            boundTree = node.midiNoteData;
            isShown   = hasMidiNote;
        }

        if (isShown) {
            row.field.editor.bindEditor(boundTree, row.property);
        }

        row.field.setVisible(isShown);
    }
}

void NodePropertyEditors::layoutRows(const juce::Font& font, int labelWidth, int rowHeight, int spacing)
{
    auto bounds = getLocalBounds();

    for (auto& row : rows) {
        row.field.label.setFont(font);

        row.field.editor.setFontHeight(ArsNovaUI::Theme::textHeight);

        if (!row.field.isVisible()) {
            continue;
        }

        bounds.removeFromTop(spacing);

        row.field.labelWidth = labelWidth;

        row.field.setBounds(bounds.removeFromTop(rowHeight));
    }
}

int NodePropertyEditors::widestLabel(const juce::Font& font) const
{
    int width = 0;

    for (const auto& row : rows) {
        const int labelWidth = juce::GlyphArrangement::getStringWidthInt(font, row.labelText);

        width = juce::jmax(width, labelWidth);
    }

    return width;
}
