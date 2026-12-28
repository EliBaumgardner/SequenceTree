export module SequenceTree.Editor:Arrow;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
import SequenceTree.Core;
import SequenceTree.Processor;
import std;

/*
    Arrow draws a connection on the canvas and shows a voice's progress along it. An arrow can
    lead to another node or end freely to set the length of a final note. Opening the label of a
    delay calculated from distance only shows the number: the patch gets a fixed delay when the
    user types a different one, so closing the label unchanged preserves the calculation even if
    the displayed number was rounded.
*/

export class Arrow : public KitUI::CanvasArrow
{
public:

    Arrow(KitUI::CanvasNode* startNode, KitUI::CanvasNode* endNode, juce::UndoManager& undoManager);
    Arrow(KitUI::CanvasNode* startNode, juce::Point<int> tipOffset, juce::UndoManager& undoManager);

    void paint  (juce::Graphics& graphics) override;
    void resized() override;

    void beginLabelEdit    () override;
    void watchDurationEdit ();

    void startProgress (int trailId, int durationMs, int elapsedMs, juce::Colour colour, bool oneShot, BridgeCommands::TrailSource source);
    void resetProgress (int trailId);
    void resetProgress ();
    void resumeProgress();
    void hideLiveTrails(bool hidden);

    bool advanceExtraAnimation() override;
    bool hasLabel             () const override;
    bool isTraversalArrow     () const;
    bool isSyncArrow          () const;
    bool isNoteArrow          () const;

    double getDuration() const;

    juce::String getLabelText() const override;

    juce::Path buildDurationPath(double durationRatio, juce::Point<float> origin) const;

    KitUI::ArrowVisual getArrowVisual() const;

    KitUI::ArrowVisual::ShaftStyle shaftStyle() const;

    static constexpr int millisecondsPerDurationPercent = 10;
    static constexpr int maximumDurationPercent         = 100;

    static constexpr float durationPathStep  = 4.0f;
    static constexpr float durationMarkAlpha = 0.35f;

    struct Trail
    {
        float progress = 0.0f;

        double startMs = 0.0;

        int durationMs = 1;

        juce::Colour colour { juce::Colours::white };

        bool active  = false;
        bool oneShot = false;

        BridgeCommands::TrailSource source = BridgeCommands::TrailSource::Live;
    };

    std::unique_ptr<KitUI::ValueEditor> valueEditor;

    std::map<int, Trail> trails;

    double pausedAtMs = 0.0;


    bool sourceHovered    = false;
    bool proximityHovered = false;

    bool trailsPaused     = false;
    bool liveTrailsHidden = false;

private:

    void addVisibleTrails(KitUI::ArrowVisual& visual) const;

    juce::UndoManager& undoManager;
};