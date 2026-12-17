module;

#include <cstddef>
#include <vector>

export module SequenceTree.Editor:Encapsulator;

import SequenceTree.Core;
import SequenceTree.Interface;
import SequenceTree.Processor;

import :Node;

/*
    Encapsulator represents a collapsed group as one node on the graph canvas. The node displays
    the group's letter and the first member's limits. EncapsulationView uses
    Encapsulator::syncHighlightsFromMembers to show when playback reaches a hidden member.
*/

class EncapsulationView;

export class Encapsulator : public Node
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
