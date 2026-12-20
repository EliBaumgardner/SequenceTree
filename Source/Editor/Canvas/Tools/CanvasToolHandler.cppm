export module SequenceTree.Editor:CanvasToolHandler;

import "Libraries/JuceInterface.h";

/*
    CanvasToolHandler defines how a graph editing tool responds to selection and mouse input.
    NodeCanvas tells the tool when the user selects it or switches away. NodeController offers
    mouse events to the active tool, which can handle a gesture or leave ordinary canvas editing
    available.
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
