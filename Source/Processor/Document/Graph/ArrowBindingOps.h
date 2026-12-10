#pragma once

#include "Core/Model/ArrowInfo.h"

#include <juce_data_structures/juce_data_structures.h>

/*
    The functions that keep an arrow's settings - its type, what its length is bound to, what one
    grid space means in milliseconds and in semitones, sync and fixed duration - in the saved graph, and that keep the pitch an arrow
    gives its target in step with where the nodes are. When a node moves, every arrow bound to pitch
    that goes into, out of or dangles from it works out its shift again and changes the target's
    pitch only by the difference from the shift it applied before, staying inside the MIDI range.
    Arrows into and out of the moved node also lose any typed duration, so their length sets it
    again.

    GraphState and NodeFactory call them after a move or a new arrow. Every write is an undo step.
*/

class GraphState;

class ArrowBindingOps {

public:

    explicit ArrowBindingOps(GraphState& graphState) : graphState(graphState) {}

    void syncPitchBindings  (int nodeId, juce::UndoManager* undoManager);
    void clearArrowDurations(int nodeId, juce::UndoManager* undoManager);

    static void                setArrowInfo(juce::ValueTree arrowTree, const ArrowInfo::Settings& arrowInfo, juce::UndoManager* undoManager);
    static ArrowInfo::Settings getArrowInfo(const juce::ValueTree& arrowTree);

private:

    void applyArrowPitchOffset(juce::ValueTree arrowTree, int targetNodeId, int deltaX, int deltaY, juce::UndoManager* undoManager);

    GraphState& graphState;
};
