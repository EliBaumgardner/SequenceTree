#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "Editor/Canvas/Tools/CanvasToolHandler.h"
#include <ArsNovaUI/Canvas/EditCanvas.h>
#include <array>
#include <optional>
#include <vector>

/*
    ValueField lets the user paint pitch, duration or velocity across nodes on NodeCanvas. The
    brightness around a node represents its current value. NodeController routes brush gestures to
    ValueField, and PaintToolSettings supplies the brush settings.

    ValueField::paintStroke changes the intensity under the brush. ValueField::densityUnderNode
    selects the highest intensity inside a node when painting and the lowest when erasing. That
    intensity determines the new value. One stroke is one undo step.
*/

class GraphState;
class Node;

class ValueField : public juce::Timer, public CanvasToolHandler
{
public:

    enum class PaintLayer;

    void setFallOff();

    ValueField(ArsNovaUI::EditCanvas& nodeCanvas, GraphState& graphState);
    ~ValueField() override;

    bool respondToToolMouse(const juce::MouseEvent& event, MouseAction action) override;

    void switchTool(juce::Component& canvas, ToolSwitch toolSwitch) override;

    void setActivePaintLayer(PaintLayer layer);
    void updateBrushCursor ();

    void refreshAround(int nodeId);
    void refresh ();

    void paintStroke(juce::Point<float> canvasPosition, bool isStart, bool erase = false);
    void reseedStroke ();
    void endStroke ();

    enum class PaintLayer  { Pitch, Duration, Velocity };
    enum class BrushStroke { Idle,  Painting, Erasing };

    static constexpr int paintLayerCount  = 3;
    static constexpr int dwellTimerHz     = 30;
    static constexpr int maximumFieldSide = 1024;
    static constexpr int falloffSteps     = 4096;
    static constexpr int colourSteps      = 1024;
    static constexpr int maximumDataValue = 127;

    static constexpr float dwellRearm         = 0.15f;
    static constexpr float fieldUnitsPerPixel = 4.0f;
    static constexpr float glowRadius         = 330.0f;
    static constexpr float maximumMidiValue   = 127.0f;
    static constexpr float falloffExponent    = 10.0f;
    static constexpr float colourBoost        = 1.6f;
    static constexpr float maximumWhiteMix    = 0.4f;

    juce::Image image;

    juce::AffineTransform imageToGraph;

    juce::Colour brushColour = juce::Colours::white;
    float        brushRadius = 12.0f;
    float        brushFlow   = 0.22f;

    PaintLayer activePaintLayer = PaintLayer::Pitch;
    float      viewZoom         = 1.0f;

    std::array<std::vector<float>, paintLayerCount> paintDensity;

private:

    void render ();
    void renderArea        (juce::Rectangle<int> area);

    void getWeightedSum(juce::Rectangle<int> area, size_t fieldWidth, size_t areaWidth);

    void accumulateNodeGlow(juce::Rectangle<int> area);

    void accumulateStroke          (juce::Point<float> from, juce::Point<float> to, bool rearm = false);
    void applyPaintToNodes         (juce::Point<float> from, juce::Point<float> to);
    void ensurePaintBuffers        ();
    void seedStrokeDensityFromNodes();

    void timerCallback() override;

    [[nodiscard]] juce::Identifier paintLayerValueId () const;
    [[nodiscard]] juce::Colour     mapFieldColour(float factor) const;

    [[nodiscard]] std::optional<float> densityUnderNode(const Node& node) const;

    struct Stroke
    {
        std::vector<float> mask;

        juce::Point<float> previousPoint;
        juce::Point<float> currentPoint;

        BrushStroke state = BrushStroke::Idle;
    };

    ArsNovaUI::EditCanvas& nodeCanvas;
    GraphState&            graphState;

    bool paintActive = false;

    std::vector<float> fieldWeightedSum;
    std::vector<float> fieldTotalWeight;
    std::vector<float> fieldCoverageProd;

    Stroke stroke;

    std::array<float, falloffSteps + 1>       falloffTable {};
    std::array<juce::Colour, colourSteps + 1> colourTable;

    juce::AffineTransform graphToImage;

    float fieldCellSize = fieldUnitsPerPixel;
};
