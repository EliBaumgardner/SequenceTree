#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

/*
    The border around the canvas: a rounded outline, with the space between it and the bars filled
    with frosted glass over the canvas. It ignores the mouse. EditorWorkspace lays it over the canvas
    and below the bars, and tells it where the canvas sits whenever the window is laid out.
*/

class NodeCanvas;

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
