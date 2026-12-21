module SequenceTree.Editor;

import "Libraries/JuceInterface.h";
import SequenceTree.Core;
import std;

PaintToolSettings::PaintToolSettings(ValueField& valueField, juce::ValueTree colourPresets, juce::UndoManager& undoManager)
    : valueField    (valueField),
      colourSelector(colourPresets, undoManager),
      sizeField     (undoManager),
      flowField     (undoManager)
{
    const float brushFlow  = juce::jlimit(minBrushFlow, maxBrushFlow, valueField.brushFlow);

    colourSelector.shape = KitUI::ColourSelector::Shape::Square;

    colourLabel.setText("colour", juce::dontSendNotification);

    configureValueFields(brushFlow);

    colourSelector.setTooltip("Brush colour");

    componentCallBack();

    addAndMakeVisible(colourLabel);
    addAndMakeVisible(colourSelector);
    addAndMakeVisible(sizeField);
    addAndMakeVisible(flowField);
}

void PaintToolSettings::paint(juce::Graphics& graphics)
{
    const KitUI::CustomLookAndFeel& lookAndFeel = KitUI::CustomLookAndFeel::get(*this);

    const int dividerWidth = getWidth() - KitUI::Theme::menuEdgeInset * 2;

    graphics.setColour(lookAndFeel.popupMenuTextColour.withAlpha(dividerAlpha));

    for (int row = 1; row < rowCount; ++row) {
        const int dividerY = row * KitUI::Theme::popupMenuItemHeight;

        graphics.fillRect(KitUI::Theme::menuEdgeInset, dividerY, dividerWidth, 1);
    }
}

void PaintToolSettings::resized()
{
    const int rowHeight = KitUI::Theme::popupMenuItemHeight;

    const juce::Rectangle<int> colourRow = getLocalBounds().withHeight(rowHeight);
    const juce::Rectangle<int> sizeRow   = colourRow.translated(0, rowHeight);
    const juce::Rectangle<int> flowRow   = sizeRow.translated(0, rowHeight);

    juce::Rectangle<int> labelArea = colourRow.withTrimmedLeft(KitUI::MenuFieldRow::labelInset).withTrimmedRight(KitUI::MenuFieldRow::edgeInset);

    const juce::Rectangle<int> swatchArea   = labelArea.removeFromRight(KitUI::MenuFieldRow::controlWidth);
    const juce::Rectangle<int> swatchBounds = swatchArea.withSizeKeepingCentre(KitUI::MenuFieldRow::controlWidth, KitUI::MenuFieldRow::controlHeight);

    colourLabel.setBounds(labelArea);
    colourSelector.setBounds(swatchBounds);
    sizeField.setBounds(sizeRow);
    flowField.setBounds(flowRow);
}

void PaintToolSettings::configureValueFields(float brushFlow)
{
    auto sizeFormat = std::make_unique<KitUI::NumberFormat>(0.0, 1.0, KitUI::ValueFormat::editableDecimalPlaces);
    auto flowFormat = std::make_unique<KitUI::NumberFormat>(0.0, 1.0, KitUI::ValueFormat::editableDecimalPlaces);

    sizeFormat->keepsTrailingZeros = true;
    flowFormat->keepsTrailingZeros = true;

    sizeField.editor.setFormat(std::move(sizeFormat));
    flowField.editor.setFormat(std::move(flowFormat));

    sizeField.editor.boundValue = juce::jmap(valueField.brushRadius, minBrushRadius, maxBrushRadius, 0.0f, 1.0f);
    flowField.editor.boundValue = juce::jmap(brushFlow, minBrushFlow, maxBrushFlow, 0.0f, 1.0f);

    sizeField.label.setText("size", juce::dontSendNotification);
    flowField.label.setText("rate", juce::dontSendNotification);
}

void PaintToolSettings::setPaintMode(ValueField::PaintLayer layer)
{
    paintLayer = layer;

    const juce::Colour savedColour = paintLayerColour();

    colourSelector.colour = savedColour;

    colourSelector.repaint();

    valueField.brushColour = savedColour;

    valueField.setActivePaintLayer(layer);
}

void PaintToolSettings::componentCallBack() {

    colourSelector.onColourPicked = [this](juce::Colour colour) {
        paintLayerColour() = colour;

        valueField.brushColour = colour;

        valueField.refresh();
    };

    sizeField.editor.onValueChange = [this] {
        const float sliderValue = static_cast<float>(sizeField.editor.boundValue.getValue());

        valueField.brushRadius = juce::jmap(sliderValue, 0.0f, 1.0f, minBrushRadius, maxBrushRadius);

        valueField.updateBrushCursor();
    };

    flowField.editor.onValueChange = [this] {
        const float sliderValue = static_cast<float>(flowField.editor.boundValue.getValue());

        valueField.brushFlow = juce::jmap(sliderValue, 0.0f, 1.0f, minBrushFlow, maxBrushFlow);
    };
}

juce::Colour& PaintToolSettings::paintLayerColour()
{
    switch (paintLayer) {
        case ValueField::PaintLayer::Velocity: return velocityColour;
        case ValueField::PaintLayer::Pitch:    return pitchColour;
    }

    return pitchColour;
}
