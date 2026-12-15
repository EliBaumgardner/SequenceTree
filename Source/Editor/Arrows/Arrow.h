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
    One arrow on the canvas. the arrow works out its duration, or the
    pitch it adds, from where its ends are and shows that as its label, unless the user typed a
    fixed duration into it. A dangling arrow, one with a loose tip, also has a count limit.

    An arrow leaving a note node also says how long that note sounds, as a share of its duration.
    It can trace that share along itself, ending short of its head or running on past it, and when
    the share is not the whole arrow it keeps a faint mark of it in the accent colour.

    It also draws playback: each traversal walking along it leaves a trail that runs from start to
    end over the note's length, from playing audio or from note preview, and the trails stand still
    while playback is paused. Trails from playing audio are not drawn while they are hidden, which
    the canvas asks for while the note preview tool is in use. Arrows leaving a traversal flag fade in only when the flag or the
    cursor is near.

    The canvas creates every arrow, and AudioCommandDrainer starts its trails.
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