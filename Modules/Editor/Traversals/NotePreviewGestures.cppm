export module SequenceTree.Editor:NotePreviewGestures;

import SequenceTree.Core;
import SequenceTree.Interface;
import SequenceTree.Processor;
import SequenceTree.Standard;

import :CanvasToolHandler;

/*
    NotePreviewGestures lets the user hear a sequence starting at a chosen node while editing the
    graph. On an Option-click, NotePreviewGestures::respondToToolMouse places the node identifier,
    traversal settings, visit count and repeat choice in TraversalSession::previewRequests.

    TraversalSession::playPreview reads the requests on the audio thread and runs the preview
    while normal playback is paused. Leaving the tool requests a stop so normal playback can
    resume.
*/

export class NodeCanvas;

export class NotePreviewGestures : public CanvasToolHandler
{
public:

    NotePreviewGestures(NodeCanvas& nodeCanvas, TraversalSession& traversalSession, TraversalState& traversalState);

    bool respondToToolMouse(const juce::MouseEvent& event, MouseAction action) override;

    void switchTool   (juce::Component& canvas, ToolSwitch toolSwitch) override;
    void toggleRepeat ();

    bool repeat = true;

    int traversalId = 1;

    juce::Value count { NodeInfo::minimumCountLimit };

private:

    juce::MouseCursor previewCursor () const;

    NodeCanvas&       nodeCanvas;
    TraversalSession& traversalSession;
    TraversalState&   traversalState;

    static constexpr int previewCursorSize = 24;
};
