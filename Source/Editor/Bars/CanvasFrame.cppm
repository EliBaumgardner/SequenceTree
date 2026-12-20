export module SequenceTree.Editor:CanvasFrame;

import "Libraries/JuceInterface.h";

/*
    CanvasFrame draws the outline around NodeCanvas and fills the gap between the canvas and the
    editor bars. EditorWorkspace places the frame above the canvas. Mouse events pass through the
    frame to the canvas beneath it.
*/

export class NodeCanvas;

class CanvasFrame : public juce::Component
{
public:

    CanvasFrame(NodeCanvas& nodeCanvas, juce::Component& menuArea, juce::Component& titleBar, juce::Component& bottomBar);

    void paint(juce::Graphics& graphics) override;

    juce::Rectangle<int> canvasArea;

private:

    static constexpr int borderReach = 2;

    NodeCanvas&      nodeCanvas;
    juce::Component& menuArea;
    juce::Component& titleBar;
    juce::Component& bottomBar;
};
