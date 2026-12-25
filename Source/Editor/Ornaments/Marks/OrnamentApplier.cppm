export module SequenceTree.Editor:OrnamentApplier;

import "JuceKit/JuceInterface.h";
import SequenceTree.Processor;
import std;

import :CanvasToolHandler;

/*
    OrnamentApplier attaches the selected ornament to a note on the main graph. The note refers to
    a phrase in the patch's library, so several notes can share one phrase. Removing the ornament
    from one note leaves the others intact.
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
