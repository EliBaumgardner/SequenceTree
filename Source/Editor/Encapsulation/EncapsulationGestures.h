#pragma once

#include <juce_data_structures/juce_data_structures.h>
#include <ArsNovaUI/Canvas/NodeManager.h>
#include "Editor/Canvas/Tools/CanvasToolHandler.h"

/*
    The grouping features of the canvas. With the span tool, clicking two nodes in one tree groups
    the nodes between them, and clicking a group dissolves it. A right-click expands a collapsed
    group, or collapses an expanded one from its first or last member. A child dragged out of a
    member of an expanded group joins the group directly after its parent, unless the parent is the
    last member. Each change is one undo step.

    NodeController routes to it, and EncapsulationView draws the result.
*/

class Node;
class EncapsulationView;
class GraphState;

class EncapsulationGestures : public CanvasToolHandler
{
public:

    EncapsulationGestures(ArsNovaUI::NodeManager& nodeManager, EncapsulationView& view, GraphState& graphState, juce::UndoManager& undoManager);

    bool respondToToolMouse          (const juce::MouseEvent& event, MouseAction action) override;
    bool toggleEncapsulationExpansion(Node& node);

    void switchTool       (juce::Component& canvas, ToolSwitch toolSwitch) override;
    void adoptCreatedChild(int parentNodeId, const juce::ValueTree& child);

    int spanAnchorNodeId = -1;

private:

    [[nodiscard]] juce::MouseCursor spanCursor() const;

    ArsNovaUI::NodeManager& nodeManager;
    EncapsulationView&      view;
    GraphState&             graphState;
    juce::UndoManager&      undoManager;

    static constexpr int spanCursorSize = 16;
};
