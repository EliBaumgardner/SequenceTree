export module SequenceTree.Editor:CanvasTools;

import "Libraries/JuceInterface.h";
import SequenceTree.Core;
import std;

import :CanvasToolHandler;

/*
    CanvasTools remembers which editing tool is selected on NodeCanvas, for example the brush or
    the note preview. Each tool's behavior is a CanvasToolHandler, which NodeController enters in
    handlers when it is built and takes out again when it is destroyed.

    The bars and keyboard commands call CanvasTools::select or CanvasTools::toggle. The tool being
    left is told first, then the new one, and onToolChanged lets EditorWorkspace mark the selected
    button. mouseTargets says whether nodes and the editors on them receive clicks while the tool
    is selected.
*/

export enum class CanvasTool : std::size_t { None, Paint, Span, NotePreview, Ornament };

class CanvasTools
{
public:

    explicit CanvasTools(KitUI::EditCanvas& canvas);

    void select(CanvasTool tool);
    void toggle(CanvasTool tool);

    static constexpr std::size_t toolCount = std::to_underlying(CanvasTool::Ornament) + 1;

    EnumArray<CanvasTool, CanvasToolHandler*, toolCount> handlers {};

    CanvasTool active = CanvasTool::None;

    CanvasToolHandler* activeHandler = nullptr;

    CanvasToolHandler::MouseTargets mouseTargets;

    std::function<void(CanvasTool)> onToolChanged;

private:

    KitUI::EditCanvas& canvas;
};
