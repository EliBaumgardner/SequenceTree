#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <span>
#include <ArsNovaUI/Canvas/EditCanvas.h>
#include "Editor/Canvas/Tools/CanvasToolHandler.h"

/*
    How groups are drawn on the canvas. A collapsed group is one node standing for its members,
    which are hidden with the arrows between them, except the last member's outgoing arrows; an
    expanded group shows its members, each ringed in the group's colour. It switches groups between
    the two, closes the gap a collapsed group leaves before the nodes after it, and lets a collapsed
    group light up when playback reaches one of its members.

    NodeCanvas owns it. It changes only what is drawn, never the graph.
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
