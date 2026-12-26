export module SequenceTree.Processor:OrnamentFigure;

import "JuceKit/JuceProcessor.h";
import JuceKit.Core;
import SequenceTree.Core;
import std;

/*
    OrnamentFigure turns a chain drawn in the ornament editor into a phrase that fits within a
    single note. Arrow lengths divide the available time among the steps. The last step inherits
    the previous length unless the user gives it an arrow with a free end.
*/

export enum class OrnamentStatus { Draft, Published, ChangesPending };

export class OrnamentFigure
{
public:

    static void setNodePosition(juce::ValueTree ornament, int nodeId, juce::Point<int> position, JuceKit::Edit edit);
    static void removeNode     (juce::ValueTree ornament, int nodeId, JuceKit::Edit edit);
    static void toggleHost     (juce::ValueTree ornament, int nodeId, JuceKit::Edit edit);

    static void addDanglingArrow   (juce::ValueTree ornament, int nodeId, juce::Point<int> tipOffset, JuceKit::Edit edit);
    static void removeDanglingArrow(juce::ValueTree ornament, JuceKit::Edit edit);
    static void setLastNodeLength  (juce::ValueTree ornament, juce::Point<int> tipOffset, JuceKit::Edit edit);

    static juce::ValueTree addNode(juce::ValueTree ornament, std::optional<int> parentNodeId, juce::Point<int> position, JuceKit::Edit edit);

    static bool isComplete(const juce::ValueTree& ornament);

    static std::vector<OrnamentInfo::Step> steps(const juce::ValueTree& figure);

    static OrnamentStatus statusOf(const juce::ValueTree& ornament);

    static constexpr int minimumOffset = -48;
    static constexpr int maximumOffset =  48;

    static constexpr int minimumVelocityPercent = 1;
    static constexpr int defaultVelocityPercent = 100;
    static constexpr int maximumVelocityPercent = 200;

private:

    static void walkChain(juce::ValueTree node, const juce::ValueTree& figure, int hostId, std::vector<OrnamentInfo::Step>& steps);
};
