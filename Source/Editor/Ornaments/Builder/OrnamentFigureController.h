#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <ArsNovaUI/Canvas/CanvasController.h>

/*
    The mouse handling of the ornament canvas. Most of it is the gestures every canvas shares:
    Shift-dragging out of the last note adds the next one, dragging moves notes, dragging the loose
    tip sets the last note's length, and a Shift right-click removes. What it adds is placing the
    first note, and a mode in which the next click picks the host note.

    OrnamentBuildPanel owns it and shows its modes on the title bar.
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