#include "GridMultiplier.h"

GridMultiplier::GridMultiplier(ArsNovaUI::EditCanvas& canvas, juce::ValueTree canvasSettings, const juce::Identifier& multiplierProperty, float baseSpacing)
    : canvas            (canvas),
      canvasSettings    (canvasSettings),
      multiplierProperty(multiplierProperty),
      baseSpacing       (baseSpacing)
{
    this->canvasSettings.addListener(this);

    valueTreePropertyChanged(this->canvasSettings, this->multiplierProperty);
}

GridMultiplier::~GridMultiplier()
{
    canvasSettings.removeListener(this);
}

void GridMultiplier::valueTreePropertyChanged(juce::ValueTree&, const juce::Identifier& property)
{
    const double multiplier = canvasSettings.getProperty(multiplierProperty, minimumMultiplier);

    if (property != multiplierProperty) {
        return;
    }

    canvas.gridSpacing = baseSpacing * static_cast<float>(multiplier);

    canvas.repaint();
}
