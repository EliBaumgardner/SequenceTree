export module SequenceTree.Editor:OrnamentFigureController;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
import SequenceTree.Processor;
import std;

/*
    OrnamentFigureController interprets mouse gestures in the ornament editor. The user can draw
    the phrase or pick the step that represents the original note. Picking takes one complete
    click so releasing the mouse over a pitch control cannot also change the step.
*/

export class OrnamentCanvas;
export class FigureDocument;

export class OrnamentFigureController : public KitUI::CanvasController
{
public:

    enum class ClickMode;

    OrnamentFigureController(OrnamentCanvas& ornamentCanvas, FigureDocument& figureDocument, OrnamentLibraries& ornamentLibraries);

    void mouseDown(const juce::MouseEvent& event) override;
    void mouseUp  (const juce::MouseEvent& event) override;

    void switchClickMode(ClickMode mode);
    void setArrowMode   (bool enabled);

    enum class ClickMode { Build, PickHost };

    static constexpr int hostCursorSize = 20;

    ClickMode clickMode = ClickMode::Build;

    std::function<void()> onClickModeChanged;
    std::function<void()> onArrowModeChanged;

private:

    OrnamentCanvas&    ornamentCanvas;
    FigureDocument&    figureDocument;
    OrnamentLibraries& ornamentLibraries;
    juce::UndoManager& undoManager;

    bool pressPickedHost = false;
};