export module SequenceTree.Processor:ArrowBindingOps;

import "Libraries/JuceProcessor.h";
import SequenceTree.Core;
import std;

/*
    ArrowBindingOps stores the settings that connect an arrow's dimensions to pitch and duration
    in GraphState. After a node moves, ArrowBindingOps::syncPitchBindings changes the target pitch
    by the difference between the new and previous offsets. Applying only the difference prevents
    repeated moves from adding the same pitch change twice.

    An interval typed on an arrow is dropped when the arrow changes length.
    ArrowBindingOps::clearArrowDurations therefore leaves the arrows between two moved nodes alone.
*/

export class GraphState;

export class ArrowBindingOps {

public:

    explicit ArrowBindingOps(GraphState& graphState) : graphState(graphState) {}

    void syncPitchBindings  (int nodeId, juce::UndoManager* undoManager);
    void clearArrowDurations(int nodeId, const std::unordered_set<int>& movedIds, juce::UndoManager* undoManager);

    static void                setArrowInfo(juce::ValueTree arrowTree, const ArrowInfo::Settings& arrowInfo, juce::UndoManager* undoManager);
    static ArrowInfo::Settings getArrowInfo(const juce::ValueTree& arrowTree);

private:

    void applyArrowPitchOffset(juce::ValueTree arrowTree, int targetNodeId, int deltaX, int deltaY, juce::UndoManager* undoManager);

    GraphState& graphState;
};
