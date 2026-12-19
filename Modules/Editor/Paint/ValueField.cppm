module;

#include <juce_graphics/juce_graphics.h>

export module SequenceTree.Editor:ValueField;

import SequenceTree.Core;
import SequenceTree.Interface;
import SequenceTree.Processor;
import std;

import :CanvasToolHandler;
import :Node;
import :ValueFieldRenderer;

/*
    ValueField lets the user paint pitch or velocity across nodes on NodeCanvas. The
    ValueFieldRenderer image shows each node's current value as brightness. NodeController
    routes brush gestures to ValueField and PaintToolSettings supplies the brush settings.

    ValueField::paintStroke changes the intensity under the brush. ValueField::densityUnderNode
    selects the highest intensity inside a node when painting and the lowest when erasing. That
    intensity determines the new value. One stroke is one undo step. A node that is not visible,
    such as a member of a collapsed group, is neither painted nor read.
*/

class ValueField : public juce::Timer, public CanvasToolHandler
{
public:

    enum class PaintLayer;

    ValueField(ArsNovaUI::EditCanvas& nodeCanvas, GraphState& graphState);
    ~ValueField() override;

    bool respondToToolMouse(const juce::MouseEvent& event, MouseAction action) override;

    void switchTool(juce::Component& canvas, ToolSwitch toolSwitch) override;

    void setActivePaintLayer(PaintLayer layer);
    void updateBrushCursor ();

    void refreshAround(int nodeId);
    void refresh      ();

    void paintStroke(juce::Point<float> canvasPosition, bool isStart, bool erase = false);
    void reseedStroke();
    void endStroke   ();

    enum class PaintLayer  { Pitch, Velocity };
    enum class BrushStroke { Idle,  Painting, Erasing };

    static constexpr int paintLayerCount = 2;
    static constexpr int dwellTimerHz    = 30;

    static constexpr float dwellRearm       = 0.15f;
    static constexpr float maximumMidiValue = static_cast<float>(maximumPaintValue);

    ValueFieldRenderer renderer;

    juce::Colour brushColour = juce::Colours::white;
    float        brushRadius = 12.0f;
    float        brushFlow   = 0.22f;

    PaintLayer activePaintLayer = PaintLayer::Pitch;
    float      viewZoom         = 1.0f;

    EnumArray<PaintLayer, std::vector<float>, paintLayerCount> paintDensity;

private:

    void accumulateStroke          (juce::Point<float> from, juce::Point<float> to, bool rearm = false);
    void applyPaintToNodes         (juce::Point<float> from, juce::Point<float> to);
    void ensurePaintBuffers        ();
    void seedStrokeDensityFromNodes();

    void timerCallback() override;

    [[nodiscard]] juce::Identifier paintLayerValueId() const;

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

    Stroke stroke;
};
