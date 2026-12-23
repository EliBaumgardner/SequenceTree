export module SequenceTree.Editor:AudioCommandDrainer;

import "Libraries/JuceInterface.h";
import SequenceTree.Processor;
import std;

/*
    AudioCommandDrainer applies playback updates to NodeCanvas on the message thread. Each display
    frame, AudioCommandDrainer::drainAll reads the node highlights, arrow progress and visit
    counts that the audio thread placed in AudioUIBridge. PlaybackOverlay makes the changes that
    concern every node or arrow.

    After a queue overflows, the remaining commands can describe an incomplete picture. The
    drainer clears stale playback indicators so the canvas can display subsequent updates.
*/

export class NodeCanvas;

class AudioCommandDrainer
{
public:

    AudioCommandDrainer(NodeCanvas& nodeCanvas, AudioUIBridge& bridge, GraphState& graphState);

    void drainAll();

private:

    void drainHighlights();
    void drainArrows    ();
    void drainCounts    ();

    [[nodiscard]] juce::Colour getTraversalColour(std::optional<int> traversalId) const;

    NodeCanvas&    nodeCanvas;
    AudioUIBridge& bridge;
    GraphState&    graphState;
};
