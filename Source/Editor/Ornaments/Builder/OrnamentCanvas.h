#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "OrnamentNode.h"
#include "Editor/Canvas/NodeArrowCanvas.h"
#include <ArsNovaUI/Canvas/GridMultiplier.h>

/*
    The canvas an ornament's figure is drawn on: its notes and arrows over grid lines, with a line
    at zero that pitch offsets are counted from, and the host note marked with an inner rim. It
    updates itself once per display frame rather than waiting for an owner to drive it, so nothing
    is built before the window has its look-and-feel.

    OrnamentBuildPanel owns it, and OrnamentFigureController routes the mouse on it.
*/

class FigureDocument;

class OrnamentCanvas : public NodeArrowCanvas
{
public:

    OrnamentCanvas(FigureDocument& document, juce::ValueTree canvasSettings);

    void paint(juce::Graphics& graphics) override;

    void rebuildFromNodeMap(const juce::ValueTree& stateTree) override;
    void nodeCreated       (ArsNovaUI::CanvasNode& node) override;
    void prepareArrow      (ArsNovaUI::CanvasArrow& arrow) override;

    void refreshHost();

    std::unique_ptr<ArsNovaUI::CanvasNode> makeNode(const juce::ValueTree& nodeTree) override;

    static constexpr int initialViewColumns = 4;

    bool rebuildRequested = false;

    juce::VBlankAttachment updateFrames;

    ArsNovaUI::GridMultiplier gridMultiplier;
};