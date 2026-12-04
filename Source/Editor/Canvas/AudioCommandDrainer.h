#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

/*
    The reader, on the message thread, of what the audio thread wants shown: it empties the queues
    AudioUIBridge fills and applies each command to the canvas, lighting or clearing nodes, moving
    progress along arrows and showing visit counts. If a queue overflowed, the commands that did
    arrive no longer describe the state, so it throws them away and resets the highlights and
    progress instead; when it is created it does the same with whatever piled up while there was no
    canvas.

    NodeCanvas runs it each time it applies updates, once per display frame.
*/

class NodeCanvas;
class AudioUIBridge;
class GraphState;

class AudioCommandDrainer
{
public:

    AudioCommandDrainer(NodeCanvas& nodeCanvas, AudioUIBridge& bridge, GraphState& graphState);

    void drainAll();

private:

    void drainHighlights();
    void drainArrows    ();
    void drainCounts    ();

    [[nodiscard]] juce::Colour getTraversalColour(int traversalId) const;

    NodeCanvas&    nodeCanvas;
    AudioUIBridge& bridge;
    GraphState&    graphState;
};
