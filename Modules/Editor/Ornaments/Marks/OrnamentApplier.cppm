module;

#include <functional>

export module SequenceTree.Editor:OrnamentApplier;

import SequenceTree.Interface;
import SequenceTree.Processor;

import :CanvasToolHandler;

/*
    OrnamentApplier handles clicks made with the ornament tool on NodeCanvas. A click on a node
    attaches the selected ornament if its sequence of notes is complete. A right-click on the
    node's OrnamentMarkView lets the user remove the attachment without deleting the ornament from
    the library.
*/

class OrnamentMarkView;

class OrnamentApplier : public CanvasToolHandler
{
public:

    OrnamentApplier(OrnamentLibraries& ornamentLibraries, juce::UndoManager& undoManager);

    bool respondToToolMouse(const juce::MouseEvent& event, MouseAction action) override;

    void switchTool        (juce::Component& canvas, ToolSwitch toolSwitch) override;
    void respondToMarkClick(const juce::MouseEvent& event, OrnamentMarkView& markView);

    std::function<void()> onDismiss;

private:

    OrnamentLibraries& ornamentLibraries;
    juce::UndoManager& undoManager;
};
