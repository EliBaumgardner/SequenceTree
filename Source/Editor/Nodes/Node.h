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
    Node represents an editable graph node on NodeCanvas. Node::setDisplayMode chooses which
    musical value the user can edit directly on the node. Separate visual indicators show
    selection, group membership and the traversals currently playing the node.

    RootNode, Modulator, TraversalFlagNode and Encapsulator specialize this component for
    different roles in the graph.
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
