module;

#include <juce_graphics/juce_graphics.h>

export module SequenceTree.Editor:PaintToolSettings;

import SequenceTree.Core;
import SequenceTree.Interface;
import SequenceTree.Standard;

import :ValueField;

/*
    PaintToolSettings controls the size, rate and colour of the brush that edits values on
    NodeCanvas. Each value the user can paint has its own colour. PaintToolSettings::setPaintMode
    selects the colour for the current pitch or velocity layer.
*/

class PaintToolSettings : public juce::Component
{
public:

    PaintToolSettings(ValueField& valueField, juce::ValueTree colourPresets, juce::UndoManager& undoManager);

    void paint(juce::Graphics& graphics) override;
    void resized () override;

    void configureValueFields(float brushFlow);
    void setPaintMode        (ValueField::PaintLayer layer);
    void componentCallBack   ();

    juce::Colour& paintLayerColour();

    static constexpr float minBrushFlow = 0.002f;
    static constexpr float maxBrushFlow = 0.25f;

    static constexpr float minBrushRadius = 1.0f;
    static constexpr float maxBrushRadius = 200.0f;
    static constexpr float dividerAlpha   = 0.25f;

    static constexpr int rowCount   = 3;
    static constexpr int menuHeight = rowCount * ArsNovaUI::Theme::popupMenuItemHeight;

    ValueField& valueField;

    juce::Colour pitchColour    = juce::Colours::red;
    juce::Colour velocityColour = juce::Colours::green;

    ValueField::PaintLayer paintLayer = ValueField::PaintLayer::Pitch;

    ArsNovaUI::CaptionLabel   colourLabel;
    ArsNovaUI::ColourSelector colourSelector;

    ArsNovaUI::MenuFieldRow sizeField;
    ArsNovaUI::MenuFieldRow flowField;
};
