#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

/*
    The interface every canvas tool implements (paint, span, note preview, ornament). While a tool
    is active, NodeController offers it each mouse press, drag and release first, and informs it
    when it is selected and left. A tool also says which parts of a node take clicks while it is
    on, and whether the canvas's ordinary editing gestures keep working beside it.
*/

class NodeCanvas;

class CanvasToolHandler
{
public:

    enum class MouseAction;
    enum class ToolSwitch;

    virtual ~CanvasToolHandler() = default;

    virtual bool respondToToolMouse(const juce::MouseEvent& event, MouseAction action) = 0;

    virtual void switchTool(NodeCanvas& canvas, ToolSwitch toolSwitch) = 0;

    enum class MouseAction { Down, Drag, Up };
    enum class ToolSwitch  { Selected, Left };

    struct MouseTargets
    {
        bool nodes     = true;
        bool nodeParts = true;
    };

    MouseTargets mouseTargets;

    bool keepsStandardEditing = false;
};
