export module SequenceTree.Editor:Node;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
import SequenceTree.Core;
import std;

/*
    Node is the base component for editable nodes on the graph and ornament canvases. It shows the
    current musical value and tracks each voice's playback highlight separately. Specialised nodes
    can change what the value means. An ornament step, for example, displays a pitch offset from
    the note it decorates.
*/

export class Node : public KitUI::CanvasNode, public juce::SettableTooltipClient
{
public:

    enum class DisplayMode { Pitch, Velocity, CountLimit, Channel, RepeatValue, Probability };

    explicit Node(juce::UndoManager& undoManager);

    void configureEditors();

    void paint(juce::Graphics& graphics) override;
    void resized() override;

    void incrementNodeValue(int incrementValue);
    void setDisplayMode    (Node::DisplayMode mode);

    void setHoverVisual    (bool isHovered) override;
    void setHighlightVisual(std::optional<int> runId, bool isHighlighted, juce::Colour colour);
    void advancePulse      (double frameSec);

    void mouseMove(const juce::MouseEvent& event) override;
    void mouseExit(const juce::MouseEvent& event) override;

    void lookAndFeelChanged() override;

    virtual void bindToTree ();
    virtual void bindValueEditorForMode ();
    void         respondToClick(juce::Point<int> localPoint) override;

    juce::String getTooltip() override;

    KitUI::NodeVisual getNodeVisual(juce::Rectangle<float> bounds) const;

    static constexpr float pulseRatePerSecond          = 4.2f;
    static constexpr float nodeEditorWidthFactor       = 0.45f;
    static constexpr float nodeEditorHeightFactor      = 0.30f;
    static constexpr float incrementButtonHeightFactor = 0.25f;
    static constexpr float nodeValueTextInsetRatio     = 0.167f;

    static constexpr int editorAreaBoundsReduction = 3;

    std::function<void(bool)> onHoverChanged;

    juce::ValueTree midiNoteData;

    Node::DisplayMode mode = Node::DisplayMode::Pitch;

    KitUI::ValueEditor countEditor;
    KitUI::ValueEditor switchCountEditor;
    KitUI::ValueEditor subLoopLimitEditor;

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

    bool isCollapsed     = false;
    bool isCollapsedExit = false;

    std::map<int, juce::Colour> activeHighlights;
    std::set<int>               pendingHighlightOffIds;

    float                  pulsePhase        = 1.0f;
    double                 lastPulseFrameSec = 0.0;
    KitUI::FrameClock::Subscription pulseFrames;

    int displayCurrentCount = 0;
    int displayCountLimit   = 1;

    int interiorLeftInset = 0;

private:

    void configureEditorBehaviour();
};
