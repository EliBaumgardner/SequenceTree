export module SequenceTree.Editor:AudioCommandDrainer;

import "JuceKit/JuceInterface.h";
import SequenceTree.Processor;
import std;

/*
    AudioCommandDrainer reads updates from the audio thread and shows each voice's progress on the
    graph. If the editor misses a node highlight or an arrow movement, it clears both animations
    so a stopped voice cannot appear to keep playing. A missing branch count affects only the
    number displayed.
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
