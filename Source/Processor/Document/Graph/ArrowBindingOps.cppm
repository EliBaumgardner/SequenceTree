export module SequenceTree.Processor:ArrowBindingOps;

import "JuceKit/JuceProcessor.h";
import JuceKit.Core;
import SequenceTree.Core;
import std;

/*
    ArrowBindingOps adjusts pitch and timing when connected nodes move. It adds only the pitch
    change caused by the drag to the destination note, so a pitch the user typed remains the
    starting point. Moving both ends of an arrow together preserves a typed delay. Moving just one
    end restores timing by distance.
*/

export class GraphState;

export class ArrowBindingOps {

public:

    explicit ArrowBindingOps(GraphState& graphState) : graphState(graphState) {}

    void syncPitchBindings  (int nodeId, JuceKit::Edit edit);
    void clearArrowDurations(int nodeId, const std::unordered_set<int>& movedIds, JuceKit::Edit edit);

    static void clearDurationOverride(juce::ValueTree arrowTree, JuceKit::Edit edit);

    static void                setArrowInfo(juce::ValueTree arrowTree, const ArrowInfo::Settings& arrowInfo, JuceKit::Edit edit);
    static ArrowInfo::Settings getArrowInfo(const juce::ValueTree& arrowTree);

private:

    void applyArrowPitchOffset(juce::ValueTree arrowTree, int targetNodeId, juce::Point<int> length, JuceKit::Edit edit);

    GraphState& graphState;
};
