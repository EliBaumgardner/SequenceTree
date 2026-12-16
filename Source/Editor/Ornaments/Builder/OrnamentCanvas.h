#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "OrnamentNode.h"
#include "Editor/Canvas/NodeArrowCanvas.h"
#include <ArsNovaUI/Canvas/GridMultiplier.h>

/*
    OrnamentCanvas displays an ornament as a chain of notes connected by arrows. The horizontal
    line at zero marks the pitch of the note being decorated. An inner ring marks the step that
    plays the decorated note itself.

    OrnamentFigureController interprets mouse input and FigureDocument applies the edits to the
    ornament.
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