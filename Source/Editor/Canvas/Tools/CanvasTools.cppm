export module SequenceTree.Editor:CanvasTools;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
import SequenceTree.Core;
import std;

import :CanvasToolHandler;

/*
    CanvasTools selects the active graph tool and determines which parts of a node still receive
    mouse input. It tells the previous tool to finish before activating the next one, so switching
    from preview to paint releases the pause on the main sequence even when a shortcut changes
    tools.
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
