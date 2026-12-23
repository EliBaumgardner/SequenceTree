export module SequenceTree.Editor:OrnamentFigureController;

import "Libraries/JuceInterface.h";
import SequenceTree.Processor;
import std;

/*
    OrnamentFigureController translates mouse gestures on OrnamentCanvas into edits to the
    ornament's sequence of notes. OrnamentFigureController::mouseDown distinguishes placing the
    first note from choosing the host, the step that plays the original decorated note. A press
    that chooses the host is finished there: OrnamentFigureController::mouseUp does not treat its
    release as a click on the note, which would change the note's value. FigureDocument enforces
    the order of the notes.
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