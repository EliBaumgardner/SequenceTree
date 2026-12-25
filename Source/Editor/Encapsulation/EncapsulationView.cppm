export module SequenceTree.Editor:EncapsulationView;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
import SequenceTree.Processor;
import std;

import :CanvasToolHandler;

/*
    EncapsulationView switches a phrase between its individual nodes and a single group symbol.
    When the phrase collapses, it shifts the following nodes on screen to close the gap. Playback
    still uses the original distances saved in the patch.
*/

export class Encapsulator;

class EncapsulationView
{
public:

    EncapsulationView(KitUI::EditCanvas& nodeCanvas, GraphState& graphState, const CanvasToolHandler::MouseTargets& mouseTargets);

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

    void repositionAll         () const;
    void refreshCollapsedArrows() const;

    KitUI::EditCanvas& nodeCanvas;
    GraphState&        graphState;

    const CanvasToolHandler::MouseTargets& mouseTargets;
};
