#pragma once

#include "Editor/Nodes/Node.h"
#include <juce_data_structures/juce_data_structures.h>
#include <ArsNovaUI/Canvas/NodeManager.h>
#include <vector>

/*
    The node that stands for a group while the group is collapsed. It shows the group's Greek letter
    and its first member's limits, and lights up when playback reaches any member; while the group
    is expanded it is hidden. NodeManager creates one for each group, and EncapsulationView keeps it
    in step with the group's members.
*/

class GraphState;
class EncapsulationView;

class Encapsulator : public Node
{
public:

    Encapsulator(juce::UndoManager& undoManager, GraphState& graphState, ArsNovaUI::NodeManager& nodeManager, EncapsulationView& view);

    void bindToTree            () override;
    void bindValueEditorForMode() override;
    void lookAndFeelChanged    () override;

    void syncHighlightsFromMembers();

    std::vector<int> memberNodeIds;
    juce::ValueTree  firstMemberValueTree;
    bool             isExpanded = false;

private:

    GraphState&             graphState;
    ArsNovaUI::NodeManager& nodeManager;
    EncapsulationView&      view;
};
