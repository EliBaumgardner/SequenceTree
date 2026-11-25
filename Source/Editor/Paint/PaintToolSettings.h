#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <ArsNovaUI/Menus/ColourSelector.h>
#include <ArsNovaUI/Editors/CaptionLabel.h>
#include "Editor/Bars/MenuFieldRow.h"
#include "ValueField.h"

/*
    The settings menu of the paint tool: the brush's colour, size and rate. It keeps a colour for
    each value the brush can paint (pitch, velocity or duration) and shows the one being painted.
    BottomBar owns it and opens it from a right-click on the paint button.
*/

class NodeCanvas;

class PaintToolSettings : public juce::Component
{
public:

    PaintToolSettings(NodeCanvas& nodeCanvas, juce::ValueTree colourPresets, juce::UndoManager& undoManager);

    void paint(juce::Graphics& graphics) override;
    void resized () override;

    void configureValueFields(ValueField& valueField, float brushFlow);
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

    NodeCanvas& nodeCanvas;

    juce::Colour pitchColour    = juce::Colours::red;
    juce::Colour velocityColour = juce::Colours::green;
    juce::Colour durationColour = juce::Colours::blue;

    ValueField::PaintLayer paintLayer = ValueField::PaintLayer::Pitch;

    ArsNovaUI::CaptionLabel   colourLabel;
    ArsNovaUI::ColourSelector colourSelector;

    MenuFieldRow sizeField;
    MenuFieldRow flowField;
};
