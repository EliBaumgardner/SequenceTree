module;

#include <cstddef>
#include <functional>
#include <memory>
#include <utility>

export module SequenceTree.Editor:NodeCanvas;

import SequenceTree.Core;
import SequenceTree.Interface;
import SequenceTree.Processor;

import :AudioCommandDrainer;
import :CanvasToolHandler;
import :DurationArrowView;
import :EncapsulationView;
import :Node;
import :NodeArrowCanvas;
import :OrnamentMarks;
import :ValueField;

/*
    NodeCanvas draws the editable graph and displays playback on the same nodes and arrows.
    NodeCanvas::rebuildFromNodeMap creates the components for the current graph. GraphDocument
    applies edits and NodeController routes mouse events to the active tool or gesture handler.

    AudioCommandDrainer updates node highlights and arrow progress on the message thread as
    playback advances.
*/

export class GraphDocument;

export class NodeCanvas : public NodeArrowCanvas
{
public:

    enum class CanvasTool : std::size_t;

    NodeCanvas(GraphDocument& graphDocument, AudioUIBridge& bridge, OrnamentLibraries& ornamentLibraries, ArsNovaUI::CustomLookAndFeel& lookAndFeel);

    ~NodeCanvas() override;

    void paint(juce::Graphics& graphics) override;

    void rebuildFromNodeMap(const juce::ValueTree& stateTree) override;
    void handleAsyncUpdate () override;

    void nodeCreated      (ArsNovaUI::CanvasNode& node) override;
    void nodeAdded        (ArsNovaUI::CanvasNode& node) override;
    void nodeRemoving     (ArsNovaUI::CanvasNode& node) override;
    void prepareArrow     (ArsNovaUI::CanvasArrow& arrow) override;
    void connectionCreated(ArsNovaUI::CanvasArrow& arrow) override;
    void updateApplied    (const AsyncUpdate& update) override;

    void setActiveTool(CanvasTool tool);
    void toggleTool   (CanvasTool tool);

    void applyViewTransform(const juce::AffineTransform& newViewTransform, float zoom);
    void setPlaybackActive (bool shouldPlay);

    void setDisplayMode     (Node::DisplayMode mode);
    void setInterceptsClicks(bool shouldIntercept, bool shouldChildrenIntercept);
    void resetTrail         (int trailId);
    void fadeFlagArrows     (juce::Point<float> cursor);
    void clearHighlights    ();

    void resetAllProgress ();
    void pauseAllProgress ();
    void resumeAllProgress ();
    void hideLiveTrails    (bool hidden);

    juce::Point<int> drawnPosition(const juce::ValueTree& nodeTree) const override;

    std::unique_ptr<ArsNovaUI::CanvasNode> makeNode(const juce::ValueTree& nodeTree) override;

    enum class CanvasTool : std::size_t { None, Paint, Span, NotePreview, Ornament };

    GraphState& graphState;

    CanvasTool activeTool = CanvasTool::None;

    static constexpr std::size_t toolCount = std::to_underlying(CanvasTool::Ornament) + 1;

    EnumArray<CanvasTool, CanvasToolHandler*, toolCount> toolHandlers {};

    CanvasToolHandler* activeToolHandler = nullptr;
    CanvasToolHandler::MouseTargets mouseTargets;

    bool playbackActive   = false;
    bool liveTrailsHidden = false;

    Node::DisplayMode displayMode = Node::DisplayMode::Pitch;

    std::function<void(CanvasTool)> onActiveToolChanged;

    static constexpr float flagProximityRadius = 28.0f;

    ValueField valueField { *this, graphState };

    AudioCommandDrainer drainer;

    EncapsulationView encapsulationView;
    DurationArrowView durationArrowView;

    OrnamentMarks  ornamentMarks;
    ArsNovaUI::GridMultiplier gridMultiplier;
};
