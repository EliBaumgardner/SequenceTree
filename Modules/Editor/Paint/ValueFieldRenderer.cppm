module;

#include <array>
#include <vector>

export module SequenceTree.Editor:ValueFieldRenderer;

import SequenceTree.Interface;
import SequenceTree.Processor;

/*
    ValueFieldRenderer draws the selected MIDI property as a glow around each node.
    ValueField uses maximumPaintValue for the brightest value when painting and rendering.

    A full rebuild fits the image to all the nodes. When one note changes, redrawAround
    blends the overlapping glows again within the affected area and returns the region
    for ValueField to repaint. NodeCanvas uses imageToGraph to align the image with the nodes.
*/

inline constexpr int maximumPaintValue = 127;

class ValueFieldRenderer
{
public:

    ValueFieldRenderer(const ArsNovaUI::NodeManager& nodes, const GraphState& graphState);

    void rebuild(const juce::Identifier& valueId, juce::Colour brushColour);

    juce::Rectangle<float> redrawAround(juce::Point<float> nodeCentre, const juce::Identifier& valueId);

    juce::Image image;

    juce::AffineTransform imageToGraph;

private:

    void prepareImage(juce::Rectangle<float> graphArea);
    void drawRegion  (juce::Rectangle<int> area, const juce::Identifier& valueId);

    void clearWeights(juce::Rectangle<int> area);
    void blendNodes  (juce::Rectangle<int> area, const juce::Identifier& valueId);
    void blendGlow   (juce::Rectangle<int> cells, juce::Point<float> nodeCentre, float valueFactor);

    static constexpr int maximumFieldSide = 1024;

    static constexpr int falloffSteps = 4096;
    static constexpr int colourSteps  = 1024;

    static constexpr float fieldUnitsPerPixel = 4.0f;
    static constexpr float glowRadius         = 330.0f;
    static constexpr float falloffExponent    = 10.0f;

    static constexpr float colourBoost     = 1.6f;
    static constexpr float maximumWhiteMix = 0.4f;

    const ArsNovaUI::NodeManager& nodes;
    const GraphState&             graphState;

    std::vector<float> fieldWeightedSum;
    std::vector<float> fieldTotalWeight;
    std::vector<float> fieldCoverageProd;

    std::array<float, falloffSteps + 1>       falloffTable {};
    std::array<juce::Colour, colourSteps + 1> colourTable;

    juce::AffineTransform graphToImage;

    float fieldCellSize = fieldUnitsPerPixel;
};
