#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <map>
#include <memory>
#include <ArsNovaUI/Canvas/CanvasArrow.h>
#include <ArsNovaUI/Editors/ValueEditor.h>
#include "Processor/Channels/BridgeCommands.h"
#include "Core/Model/ArrowInfo.h"
#include <ArsNovaUI/Theme/Visuals.h>

/*
    Arrow draws a connection between nodes or an arrow with a free end. ArrowInfo::Settings
    determines how the distance between the endpoints affects the pitch or duration shown on the
    canvas.

    During playback and note previews, AudioCommandDrainer calls Arrow::startProgress to show a
    traversal moving along the arrow. The note can stop sounding before or after the traversal
    reaches the arrowhead.
*/

class Arrow : public ArsNovaUI::CanvasArrow
{
public:

    Arrow(ArsNovaUI::CanvasNode* startNode, ArsNovaUI::CanvasNode* endNode, juce::UndoManager& undoManager);
    Arrow(ArsNovaUI::CanvasNode* startNode, juce::Point<int> tipOffset, juce::UndoManager& undoManager);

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

    ArsNovaUI::ArrowVisual getArrowVisual() const;

    ArsNovaUI::ArrowVisual::ShaftStyle shaftStyle() const;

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

    std::unique_ptr<ArsNovaUI::ValueEditor> valueEditor;

    std::map<int, Trail> trails;

    double pausedAtMs = 0.0;

    int seededDuration = ArrowInfo::noDurationOverride;

    bool sourceHovered    = false;
    bool proximityHovered = false;

    bool trailsPaused     = false;
    bool liveTrailsHidden = false;

private:

    void addVisibleTrails(ArsNovaUI::ArrowVisual& visual) const;
};