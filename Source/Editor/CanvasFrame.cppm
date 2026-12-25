export module SequenceTree.Editor:CanvasFrame;

import "JuceKit/JuceInterface.h";

/*
    CanvasFrame draws the border where the graph meets the editor controls. The border overlaps
    the canvas but lets mouse input through so nodes remain draggable at the edges.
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
