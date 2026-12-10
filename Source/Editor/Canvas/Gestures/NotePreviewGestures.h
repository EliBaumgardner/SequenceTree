#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "CanvasToolHandler.h"
#include "Core/Model/NodeInfo.h"

/*
    The note preview tool: option-clicking a node with it plays a walk from that node with the
    traversal chosen in the traversal menu and the count and repeat set from the bottom bar; repeat
    starts on. While the tool is on, the graph can still be edited as usual (nodes added, moved and
    changed), so a change can be heard in the previewed part straight away. Playback's own
    traversals still stand still so only the preview is heard, and their trails are hidden so only
    the preview's trails show; they come back and run on from where they stopped when the tool is
    left. It only tells the audio thread that the tool is in use and sends start, stop and repeat
    requests through a queue; the walk itself runs in playback's separate preview traversals.

    PluginEditor owns it, because the bottom bar and the traversal menu set it up, and
    NodeController routes clicks to it.
*/

class TraversalSession;
class TraversalState;

class NotePreviewGestures : public CanvasToolHandler
{
public:

    NotePreviewGestures(TraversalSession& traversalSession, TraversalState& traversalState);

    bool respondToToolMouse(const juce::MouseEvent& event, MouseAction action) override;

    void switchTool(NodeCanvas& canvas, ToolSwitch toolSwitch) override;
    void toggleRepeat ();

    bool repeat = true;

    int traversalId = 1;

    juce::Value count { NodeInfo::minimumCountLimit };

private:

    juce::MouseCursor previewCursor () const;

    TraversalSession& traversalSession;
    TraversalState&   traversalState;

    static constexpr int previewCursorSize = 24;
};
