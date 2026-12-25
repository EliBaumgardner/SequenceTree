export module SequenceTree.Editor:Encapsulator;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
import SequenceTree.Core;
import SequenceTree.Processor;
import std;

import :Node;

/*
    Encapsulator represents a grouped phrase as a single node on the graph. Its count control
    edits the first member's limit because that node governs entry to the phrase. When the group
    is collapsed, the symbol lights up whenever a member plays.
*/

class EncapsulationView;

export class Encapsulator : public Node
{
public:

    Encapsulator(juce::UndoManager& undoManager, GraphState& graphState, KitUI::NodeManager& nodeManager, EncapsulationView& view);

    void bindToTree            () override;
    void bindValueEditorForMode() override;
    void lookAndFeelChanged    () override;

    void syncHighlightsFromMembers();

    std::vector<int> memberNodeIds;
    juce::ValueTree  firstMemberValueTree;
    bool             isExpanded = false;

private:

    GraphState&             graphState;
    KitUI::NodeManager& nodeManager;
    EncapsulationView&      view;
};
