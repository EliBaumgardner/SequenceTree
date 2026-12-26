export module SequenceTree.Editor:ValueFieldRenderer;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
import SequenceTree.Core;
import SequenceTree.Processor;
import std;

/*
    ValueFieldRenderer draws the pitch or velocity of nearby notes as overlapping patches of
    colour behind the graph. When one value changes, the renderer blends all the notes
    contributing to that area again so the colours of neighbouring notes remain visible.
*/

inline constexpr int minimumPaintValue = NodeInfo::minimumMidiPitch;
inline constexpr int maximumPaintValue = NodeInfo::maximumMidiPitch;

class ValueFieldRenderer
{
public:

    ValueFieldRenderer(const KitUI::NodeManager& nodes, const GraphState& graphState);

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

    const KitUI::NodeManager& nodes;
    const GraphState&         graphState;

    std::vector<float> fieldWeightedSum;
    std::vector<float> fieldTotalWeight;
    std::vector<float> fieldCoverageProd;

    std::array<float, falloffSteps + 1>       falloffTable {};
    std::array<juce::Colour, colourSteps + 1> colourTable;

    juce::AffineTransform graphToImage;

    float fieldCellSize = fieldUnitsPerPixel;
};
