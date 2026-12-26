export module SequenceTree.Editor:NotePreviewGestures;

import "JuceKit/JuceInterface.h";
import SequenceTree.Core;
import SequenceTree.Processor;
import std;

import :CanvasToolHandler;

/*
    NotePreviewGestures lets the user Option-click a node to hear the branch from there while the
    main sequence pauses. Leaving the tool must stop a repeating preview, even when the editor
    closes. If the audio thread's request queue is full, the tool sets a separate stop flag that
    playback checks before reading the queue.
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

    int traversalId = TraversalState::defaultTraversalId;

    juce::Value count { NodeInfo::minimumCountLimit };

private:

    static void drawQuaver(juce::Graphics& graphics, juce::Rectangle<int> area);

    NodeCanvas&       nodeCanvas;
    TraversalSession& traversalSession;
    TraversalState&   traversalState;

    static constexpr int previewCursorSize = 24;
};
