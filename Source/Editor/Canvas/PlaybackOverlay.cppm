export module SequenceTree.Editor:PlaybackOverlay;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
import std;

import :CanvasTools;

/*
    PlaybackOverlay coordinates node highlights and moving lines on the graph as playback starts,
    pauses and resumes. During a preview it hides the paused sequence's lines without losing their
    positions, even when the preview follows the same arrows.
*/

class PlaybackOverlay
{
public:

    PlaybackOverlay(const KitUI::NodeManager& nodes, const KitUI::ArrowManager& arrows, const CanvasTools& tools);

    void setPlaybackActive(bool shouldPlay);
    void clearHighlights  ();

    void resetTrail       (int trailId);
    void resetAllProgress ();
    void pauseAllProgress ();
    void resumeAllProgress();
    void hideLiveTrails   (bool hidden);

    bool playbackActive   = false;
    bool liveTrailsHidden = false;

private:

    const KitUI::NodeManager&  nodes;
    const KitUI::ArrowManager& arrows;
    const CanvasTools&         tools;
};
