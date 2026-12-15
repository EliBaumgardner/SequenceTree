#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <map>
#include <set>

#include "Core/Model/NodeInfo.h"
#include <ArsNovaUI/Buttons/IconButton.h>
#include <ArsNovaUI/Canvas/CanvasNode.h>
#include <ArsNovaUI/Editors/ValueEditor.h>
#include <ArsNovaUI/Theme/Visuals.h>

/*
    One node of the graph on the canvas, drawn as a circle. It shows the value the display mode
    picks (pitch, velocity, count limit and so on) in a field the user can edit, with small badges
    for its limits, and shows how the node stands right now: selected, outlined, in a group, or lit
    in the colour of each traversal playing it, with a pulse as a highlight begins.

    Root nodes, modulators, traversal flags and groups are variations of it. NodeManager creates
    every node, and NodeController routes the mouse to it.
*/

class Node : public ArsNovaUI::CanvasNode, public juce::SettableTooltipClient
{
public:

    enum class DisplayMode { Pitch, Velocity, Duration, CountLimit, Channel, RepeatValue, Probability };

    explicit Node(juce::UndoManager& undoManager);

    void configureEditors();

    void paint(juce::Graphics& graphics) override;
    void resized() override;

    void incrementNodeValue(int incrementValue);
    void setDisplayMode    (Node::DisplayMode mode);

    void setHoverVisual    (bool isHovered) override;
    void setHighlightVisual(int runId, bool isHighlighted, juce::Colour colour);
    void advancePulse      (double frameSec);

    void mouseMove(const juce::MouseEvent& event) override;
    void mouseExit(const juce::MouseEvent& event) override;

    void lookAndFeelChanged() override;

    virtual void bindToTree ();
    virtual void bindValueEditorForMode ();
    void         respondToClick(juce::Point<int> localPoint) override;

    juce::String getTooltip() override;

    ArsNovaUI::NodeVisual getNodeVisual(juce::Rectangle<float> bounds) const;

    static constexpr float pulseRatePerSecond          = 4.2f;
    static constexpr float nodeEditorWidthFactor       = 0.45f;
    static constexpr float nodeEditorHeightFactor      = 0.30f;
    static constexpr float incrementButtonHeightFactor = 0.25f;
    static constexpr float nodeValueTextInsetRatio     = 0.167f;

    static constexpr int editorAreaBoundsReduction = 3;

    std::function<void(bool)> onHoverChanged;

    juce::ValueTree midiNoteData;

    Node::DisplayMode mode = Node::DisplayMode::Pitch;

    ArsNovaUI::ValueEditor countEditor;
    ArsNovaUI::ValueEditor switchCountEditor;
    ArsNovaUI::ValueEditor subLoopLimitEditor;

    juce::Rectangle<int> incrementUpBounds;
    juce::Rectangle<int> incrementDownBounds;

    juce::Colour nodeColour;
    juce::Colour encapsulationRingColour;

    NodeInfo::Kind nodeType = NodeInfo::Kind::Node;

    bool showIncrementButtons  = false;
    bool isHighlighted         = false;
    bool isOutlined            = false;
    bool hasInnerRim           = false;
    bool isEncapsulationRinged = false;

    std::map<int, juce::Colour> activeHighlights;
    std::set<int>               pendingHighlightOffIds;

    float                  pulsePhase        = 1.0f;
    double                 lastPulseFrameSec = 0.0;
    ArsNovaUI::FrameClock::Subscription pulseFrames;

    int displayCurrentCount = 0;
    int displayCountLimit   = 1;

    int interiorLeftInset = 0;

private:

    void configureEditorBehaviour();
};
