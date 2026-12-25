export module SequenceTree.Processor:EncapsulationOps;

import "JuceKit/JuceProcessor.h";
import JuceKit.Core;
import std;

/*
    EncapsulationOps records which nodes form a group in the patch and in what order. The phrase
    keeps its connections while grouped. Dissolving the group leaves the phrase in place, while
    deleting the group also removes its nodes and the arrows leading to them.
*/

export class GraphState;

class EncapsulationOps {

public:

    explicit EncapsulationOps(GraphState& graphState) : graphState(graphState) {}

    juce::ValueTree create(std::span<const int> memberNodeIds, JuceKit::Edit edit);

    void dissolve       (int encapsulatorId, JuceKit::Edit edit);
    void removeGroup    (int encapsulatorId, JuceKit::Edit edit);
    void insertNodeAfter(int nodeId, int siblingNodeId, JuceKit::Edit edit);
    void removeMember   (int nodeId, int encapsulatorId, JuceKit::Edit edit);

    [[nodiscard]] std::vector<int> memberIds(int encapsulatorId) const;

    [[nodiscard]] int unusedLabel() const;

private:

    GraphState& graphState;
};
