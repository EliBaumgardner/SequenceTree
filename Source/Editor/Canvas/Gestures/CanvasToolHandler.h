#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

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
};
