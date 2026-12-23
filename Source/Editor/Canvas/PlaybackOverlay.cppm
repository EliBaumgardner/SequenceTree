export module SequenceTree.Editor:PlaybackOverlay;

import "Libraries/JuceInterface.h";
import std;

import :CanvasTools;

/*
    PlaybackOverlay shows playback on the nodes and arrows of NodeCanvas: a node lights up while
    its note sounds, and a colored trail moves along each arrow a traversal takes.
    AudioCommandDrainer passes on what the audio thread reports, and PlaybackOverlay changes every
    node or arrow the report concerns. All of it runs on the message thread.

    Trails freeze when playback stops and continue when it starts again. While the note preview
    tool is selected, NotePreviewGestures hides the trails of playback so that only the preview's
    own trails are seen.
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
