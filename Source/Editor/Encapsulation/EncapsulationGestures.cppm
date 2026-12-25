export module SequenceTree.Editor:EncapsulationGestures;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
import SequenceTree.Core;
import SequenceTree.Processor;
import std;

import :CanvasToolHandler;
import :Node;

/*
    EncapsulationGestures lets the user group a phrase by clicking its endpoints with the span
    tool. The path through the graph determines which node comes first, so the user can select the
    ends in either order. A click in another tree starts a new span there.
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

    void extendSpan(Node& clickedNode);

    KitUI::NodeManager& nodeManager;
    EncapsulationView&  view;
    GraphState&         graphState;
    juce::UndoManager&  undoManager;

    static constexpr int spanCursorSize = 16;
};
