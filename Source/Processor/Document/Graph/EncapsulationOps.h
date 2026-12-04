#pragma once

#include <juce_data_structures/juce_data_structures.h>

#include <span>
#include <vector>

/*
    The functions that create, change and remove groups of nodes. A group is a node of its own that
    lists its members in order, and each member names its group; every change here updates both
    sides together, so the two always agree. Removing a group can keep its members in the graph or
    delete them with it, and a group that loses its last member is dissolved.

    GraphState owns it and uses it whenever a group or one of its members is removed.
*/

class GraphState;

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
