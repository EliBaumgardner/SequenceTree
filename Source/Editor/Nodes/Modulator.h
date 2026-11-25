#pragma once

#include <juce_graphics/juce_graphics.h>
#include "Node.h"

/*
    The node for a modulator, drawn as a square with the same area as a node's circle. In pitch
    display it shows the modulator's amount, a signed offset of up to 48, instead of a note's pitch,
    and arrows stop at the edge of the square. NodeManager creates it for every kind of modulator.
*/

class NodeCanvas;

class Modulator : public Node
{
public:

    explicit Modulator(juce::UndoManager& undoManager);

    void paint(juce::Graphics& graphics) override;

    void bindValueEditorForMode() override;

    bool hitTest(int x, int y) override;

    float getBodyExtent(juce::Point<float> approachDirection) const override;

    juce::Rectangle<float> getSquareBounds() const;

    static constexpr int minimumPitchOffset = -48;
    static constexpr int maximumPitchOffset =  48;

    static constexpr float equalAreaSideFactor = 0.8862f;
};
