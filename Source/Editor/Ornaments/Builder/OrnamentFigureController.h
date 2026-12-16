#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <ArsNovaUI/Canvas/CanvasController.h>

/*
    OrnamentFigureController translates mouse gestures on OrnamentCanvas into edits to the
    ornament's sequence of notes. OrnamentFigureController::mouseDown distinguishes placing the
    first note from choosing the host, the step that plays the original decorated note.
    FigureDocument enforces the order of the notes.
*/

class OrnamentCanvas;
class FigureDocument;
class OrnamentLibraries;

class OrnamentFigureController : public ArsNovaUI::CanvasController
{
public:

    enum class ClickMode;

    OrnamentFigureController(OrnamentCanvas& ornamentCanvas, FigureDocument& figureDocument, OrnamentLibraries& ornamentLibraries);

    void mouseDown(const juce::MouseEvent& event) override;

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
};