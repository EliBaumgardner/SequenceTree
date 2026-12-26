export module SequenceTree.Editor:AudioCommandDrainer;

import "JuceKit/JuceInterface.h";
import SequenceTree.Processor;
import std;

/*
    AudioCommandDrainer reads updates from the audio thread and shows each voice's progress on the
    graph. If a full queue made the audio thread drop a node highlight or an arrow movement, it
    clears every highlight and arrow trail so a stopped voice cannot appear to keep playing.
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

    [[nodiscard]] juce::Colour getTraversalColour(std::optional<int> traversalId) const;

    NodeCanvas&    nodeCanvas;
    AudioUIBridge& bridge;
    GraphState&    graphState;
};
