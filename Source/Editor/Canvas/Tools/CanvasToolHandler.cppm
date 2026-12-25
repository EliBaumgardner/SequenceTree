export module SequenceTree.Editor:CanvasToolHandler;

import "JuceKit/JuceInterface.h";

/*
    CanvasToolHandler defines how a graph tool takes control of mouse input and releases it when
    the user switches tools. A tool can claim only the gestures it needs. Preview can take an
    Option-click to play a branch while leaving ordinary node dragging available.
*/

class CanvasToolHandler
{
public:

    enum class MouseAction;
    enum class ToolSwitch;

    virtual ~CanvasToolHandler() = default;

    virtual bool respondToToolMouse(const juce::MouseEvent& event, MouseAction action) = 0;

    virtual void switchTool(juce::Component& canvas, ToolSwitch toolSwitch) = 0;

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
