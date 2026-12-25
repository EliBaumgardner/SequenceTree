export module SequenceTree.Editor:PaintToolSettings;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
import SequenceTree.Core;
import std;

import :ValueField;

/*
    PaintToolSettings lets the user adjust the brush that changes pitch or velocity across a group
    of notes. The controls remember a colour for each property, helping the user tell which one
    the brush will change.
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
    static constexpr int menuHeight = rowCount * KitUI::Theme::popupMenuItemHeight;

    ValueField& valueField;

    juce::Colour pitchColour    = juce::Colours::red;
    juce::Colour velocityColour = juce::Colours::green;

    ValueField::PaintLayer paintLayer = ValueField::PaintLayer::Pitch;

    KitUI::CaptionLabel   colourLabel;
    KitUI::ColourSelector colourSelector;

    KitUI::MenuFieldRow sizeField;
    KitUI::MenuFieldRow flowField;
};
