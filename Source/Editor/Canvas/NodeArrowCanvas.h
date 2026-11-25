#pragma once

#include <ArsNovaUI/Canvas/EditCanvas.h>
#include <ArsNovaUI/Canvas/CanvasDocument.h>
#include <ArsNovaUI/Canvas/CanvasNode.h>
#include <ArsNovaUI/Canvas/CanvasArrow.h>

/*
    The canvas of nodes and arrows that the graph and the ornament figure editor share. It makes
    every connection an Arrow and redraws whatever a change to a node or arrow affects - size,
    pitch, velocity, colour, ornament, duration or arrow settings - which the generic canvas library
    does not know about. Which kind of node each tree becomes is left to each of the two canvases.
*/

class NodeArrowCanvas : public ArsNovaUI::EditCanvas, public juce::TooltipClient
{
public:

    explicit NodeArrowCanvas(ArsNovaUI::CanvasDocument& document);

    void treePropertyChanged(const juce::ValueTree& tree, const juce::Identifier& propertyIdentifier) override;

    juce::String getTooltip() override;

    std::unique_ptr<ArsNovaUI::CanvasArrow> makeArrow        (ArsNovaUI::CanvasNode* startNode, ArsNovaUI::CanvasNode* endNode) override;
    std::unique_ptr<ArsNovaUI::CanvasArrow> makeDanglingArrow(ArsNovaUI::CanvasNode* startNode, juce::Point<int> tipOffset) override;
};
