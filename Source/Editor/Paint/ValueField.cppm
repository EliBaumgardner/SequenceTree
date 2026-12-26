export module SequenceTree.Editor:ValueField;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
import SequenceTree.Core;
import SequenceTree.Processor;
import std;

import :CanvasToolHandler;
import :Node;
import :ValueFieldRenderer;

/*
    ValueField converts a brush stroke across visible notes into changes in pitch or velocity. It
    samples the area of each node so even a stroke grazing the edge has an effect. Painting uses
    the highest value under the node and erasing uses the lowest. One undo reverses the entire
    stroke.
*/

class ValueField : public juce::Timer, public CanvasToolHandler
{
public:

    enum class PaintLayer;

    ValueField(KitUI::EditCanvas& nodeCanvas, GraphState& graphState);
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
    void writePaintedValue         (int nodeId, const Node& node, const juce::Identifier& valueId);
    void ensurePaintBuffers        ();
    void seedStrokeDensityFromNodes();

    void timerCallback() override;

    [[nodiscard]] juce::Identifier paintLayerValueId() const;

    [[nodiscard]] std::optional<float> densityUnderNode(const Node& node) const;

    [[nodiscard]] bool strokeReaches(juce::Point<float> from, juce::Point<float> to, const KitUI::CanvasNode& node) const;

    struct Stroke
    {
        std::vector<float> mask;

        juce::Point<float> previousPoint;
        juce::Point<float> currentPoint;

        BrushStroke state = BrushStroke::Idle;
    };

    KitUI::EditCanvas& nodeCanvas;
    GraphState&        graphState;

    bool paintActive = false;

    Stroke stroke;
};
