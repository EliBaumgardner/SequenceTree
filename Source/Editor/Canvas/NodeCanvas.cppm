export module SequenceTree.Editor:NodeCanvas;

import "Libraries/JuceInterface.h";
import SequenceTree.Core;
import SequenceTree.Processor;
import std;

import :AudioCommandDrainer;
import :CanvasTools;
import :DurationArrowView;
import :EncapsulationView;
import :Node;
import :NodeArrowCanvas;
import :OrnamentMarks;
import :PlaybackOverlay;
import :ValueField;

/*
    NodeCanvas draws the editable graph and displays playback on the same nodes and arrows.
    NodeCanvas::rebuildFromNodeMap creates the components for the current graph. GraphDocument
    applies edits and NodeController routes mouse events to the active tool or gesture handler.
    CanvasTools holds which tool is active.

    Once per display frame NodeCanvas::handleAsyncUpdate runs on the message thread. It applies
    the document changes made since the last frame, and AudioCommandDrainer passes what the audio
    thread reported to PlaybackOverlay, which shows highlights and arrow progress.
*/

export class GraphDocument;

export class NodeCanvas : public NodeArrowCanvas
{
public:

    NodeCanvas(GraphDocument& graphDocument, AudioUIBridge& bridge, OrnamentLibraries& ornamentLibraries, KitUI::CustomLookAndFeel& lookAndFeel);

    ~NodeCanvas() override;

    void paint(juce::Graphics& graphics) override;

    void rebuildFromNodeMap(const juce::ValueTree& stateTree) override;
    void handleAsyncUpdate () override;

    void nodeCreated      (KitUI::CanvasNode& node) override;
    void nodeAdded        (KitUI::CanvasNode& node) override;
    void nodeRemoving     (KitUI::CanvasNode& node) override;
    void prepareArrow     (KitUI::CanvasArrow& arrow) override;
    void connectionCreated(KitUI::CanvasArrow& arrow) override;
    void updateApplied    (const AsyncUpdate& update) override;

    void applyViewTransform(const juce::AffineTransform& newViewTransform, float zoom);
    void setDisplayMode    (Node::DisplayMode mode);
    void fadeFlagArrows    (juce::Point<float> cursor);

    juce::Point<int> drawnPosition(const juce::ValueTree& nodeTree) const override;

    std::unique_ptr<KitUI::CanvasNode> makeNode(const juce::ValueTree& nodeTree) override;

    GraphState& graphState;

    CanvasTools     tools           { *this };
    PlaybackOverlay playbackOverlay { nodeManager, arrowManager, tools };

    Node::DisplayMode displayMode = Node::DisplayMode::Pitch;

    static constexpr float flagProximityRadius = 28.0f;

    ValueField valueField { *this, graphState };

    AudioCommandDrainer drainer;

    EncapsulationView encapsulationView;
    DurationArrowView durationArrowView;

    OrnamentMarks  ornamentMarks;
    KitUI::GridMultiplier gridMultiplier;
};
