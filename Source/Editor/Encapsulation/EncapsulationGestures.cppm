export module SequenceTree.Editor:EncapsulationGestures;

import "Libraries/JuceInterface.h";
import SequenceTree.Core;
import SequenceTree.Processor;
import std;

import :CanvasToolHandler;
import :Node;

/*
    EncapsulationGestures groups nodes on NodeCanvas. With the span tool active, the user clicks
    two nodes in one tree, in either order. GraphState::nodeIdsBetween gives the nodes of the
    group: the path between the two and the branches that leave it. Clicking the group with the
    span tool dissolves it.

    NodeController also routes requests to expand or collapse a group here. EncapsulationView
    changes which members are visible while preserving the group.
*/

class EncapsulationView;

class EncapsulationGestures : public CanvasToolHandler
{
public:

    EncapsulationGestures(KitUI::NodeManager& nodeManager, EncapsulationView& view, GraphState& graphState, juce::UndoManager& undoManager);

    bool respondToToolMouse          (const juce::MouseEvent& event, MouseAction action) override;
    bool toggleEncapsulationExpansion(Node& node);

    void switchTool       (juce::Component& canvas, ToolSwitch toolSwitch) override;
    void adoptCreatedChild(int parentNodeId, const juce::ValueTree& child);

    std::optional<int> spanAnchorNodeId {};

private:

    [[nodiscard]] juce::MouseCursor spanCursor() const;

    void extendSpan(Node& clickedNode);

    KitUI::NodeManager& nodeManager;
    EncapsulationView&  view;
    GraphState&         graphState;
    juce::UndoManager&  undoManager;

    static constexpr int spanCursorSize = 16;
};
