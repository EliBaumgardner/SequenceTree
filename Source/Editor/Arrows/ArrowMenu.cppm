export module SequenceTree.Editor:ArrowMenu;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
import SequenceTree.Processor;

/*
    ArrowMenu lets the user restrict which voices may follow one arrow. A blocked voice can still
    reach the same note by another route. If the arrow leads to a pattern that changes pitch or
    timing, the user can also choose whether returning to the pattern restarts it.
*/

export class Arrow;

class ArrowMenu
{
public:

    ArrowMenu(juce::Component& nodeCanvas, GraphState& graphState, juce::UndoManager& undoManager);
    ~ArrowMenu();

    void showArrowContextMenu(Arrow* arrow);

private:

    void setArrowSync(const Arrow* arrow, bool shouldSync);

    bool connectsToModulatorRoot(const Arrow* arrow) const;

    juce::ValueTree connectionTreeFor(const Arrow* arrow) const;

    juce::Component&   nodeCanvas;
    GraphState&        graphState;
    juce::UndoManager& undoManager;

    KitUI::PopupWindowLauncher traversalGateLauncher { "Allowed Traversals" };
};
