#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "CanvasToolHandler.h"
#include "Core/Model/NodeInfo.h"

/*
    The note preview tool: clicking a node with it plays a walk from that node with the traversal
    chosen in the traversal menu and the count and repeat set from the bottom bar. While the tool is
    in use, playback's own traversals stand still so only the preview is heard. It only tells the
    audio thread that the tool is in use and sends start, stop and repeat requests through a queue;
    the walk itself runs in playback's separate preview traversals.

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

    bool repeat = false;

    int traversalId = 1;

    juce::Value count { NodeInfo::minimumCountLimit };

private:

    juce::MouseCursor previewCursor () const;

    TraversalSession& traversalSession;
    TraversalState&   traversalState;

    static constexpr int previewCursorSize = 24;
};
