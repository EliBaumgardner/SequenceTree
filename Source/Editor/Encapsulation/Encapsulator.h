#pragma once

#include "Editor/Nodes/Node.h"
#include <juce_data_structures/juce_data_structures.h>
#include <ArsNovaUI/Canvas/NodeManager.h>
#include <vector>

/*
    Encapsulator represents a collapsed group as one node on the graph canvas. The node displays
    the group's letter and the first member's limits. EncapsulationView uses
    Encapsulator::syncHighlightsFromMembers to show when playback reaches a hidden member.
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
