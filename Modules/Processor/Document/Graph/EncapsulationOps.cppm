module;

#include <span>
#include <vector>

export module SequenceTree.Processor:EncapsulationOps;

import SequenceTree.Libraries;

/*
    EncapsulationOps manages groups in GraphState. Each group records its members in order and
    each member identifies its group. EncapsulationOps updates both records together when
    membership changes.

    Dissolving a group keeps its nodes in the graph. Removing the last member also removes the
    empty group.
*/

export class GraphState;

class EncapsulationOps {

public:

    explicit EncapsulationOps(GraphState& graphState) : graphState(graphState) {}

    juce::ValueTree create(std::span<const int> memberNodeIds, juce::UndoManager* undoManager);

    void dissolve       (int encapsulatorId, juce::UndoManager* undoManager);
    void removeGroup    (int encapsulatorId, juce::UndoManager* undoManager);
    void insertNodeAfter(int nodeId, int siblingNodeId, juce::UndoManager* undoManager);
    void removeMember   (int nodeId, int encapsulatorId, juce::UndoManager* undoManager);

    [[nodiscard]] std::vector<int> memberIds(int encapsulatorId) const;

    [[nodiscard]] int unusedLabel() const;

private:

    GraphState& graphState;
};
