#pragma once

#include <juce_data_structures/juce_data_structures.h>
#include <ArsNovaUI/Canvas/NodeManager.h>
#include "Editor/Canvas/Tools/CanvasToolHandler.h"

/*
    EncapsulationGestures handles grouping on NodeCanvas. With the span tool active, the user
    selects two nodes in one tree to group the path between them. Clicking the group with the span
    tool dissolves it.

    NodeController also routes requests to expand or collapse a group here. EncapsulationView
    changes which members are visible while preserving the group.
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
