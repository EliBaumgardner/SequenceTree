#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <span>
#include <ArsNovaUI/Canvas/EditCanvas.h>
#include "Editor/Canvas/Tools/CanvasToolHandler.h"

/*
    EncapsulationView changes how a group appears on NodeCanvas. Collapsing the group hides the
    member nodes and their internal arrows behind one Encapsulator. Expanding the group reveals
    the members and outlines them in the group colour.

    EncapsulationView::syncHighlights shows playback on the collapsed group when a member is
    playing. The saved connections remain unchanged.
*/

class Encapsulator;
class GraphState;

class EncapsulationView
{
public:

    EncapsulationView(ArsNovaUI::EditCanvas& nodeCanvas, GraphState& graphState, const CanvasToolHandler::MouseTargets& mouseTargets);

    void clearOutlines    () const;
    void collapse         (int encapsulatorId) const;
    void expand           (int encapsulatorId) const;
    void refreshMembership(int encapsulatorId) const;
    void collapseAll      () const;

    void showMembers   (std::span<const int> memberNodeIds) const;
    void syncHighlights() const;
    void recolourGroup (const Encapsulator& encapsulator) const;

    [[nodiscard]] juce::Point<int> collapsedSpanShift(int nodeId) const;

private:

    bool applyCollapsedState(int encapsulatorId) const;
    void repositionAll() const;

    ArsNovaUI::EditCanvas& nodeCanvas;
    GraphState&            graphState;

    const CanvasToolHandler::MouseTargets& mouseTargets;
};
