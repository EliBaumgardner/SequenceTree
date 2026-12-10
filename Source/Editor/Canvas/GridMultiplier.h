#pragma once

#include <juce_data_structures/juce_data_structures.h>
#include <ArsNovaUI/Canvas/EditCanvas.h>

/*
    The link between a canvas's grid spacing and the multiplier stored in the canvas settings:
    whenever that multiplier changes, by the user or by a loaded patch, the canvas's grid lines and
    snap points are spaced at the canvas's base spacing times it and redrawn. The graph canvas
    (based on ArrowInfo's grid space) and the ornament canvas (based on a figure row) each own one,
    each following its own multiplier.
*/

class GridMultiplier : public juce::ValueTree::Listener
{
public:

    GridMultiplier(ArsNovaUI::EditCanvas& canvas, juce::ValueTree canvasSettings, const juce::Identifier& multiplierProperty, float baseSpacing);
    ~GridMultiplier() override;

    void valueTreePropertyChanged(juce::ValueTree& tree, const juce::Identifier& property) override;

    static constexpr double minimumMultiplier = 1.0;
    static constexpr double maximumMultiplier = 4.0;

private:

    ArsNovaUI::EditCanvas& canvas;

    juce::ValueTree canvasSettings;

    juce::Identifier multiplierProperty;

    float baseSpacing;
};
