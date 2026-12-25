export module SequenceTree.Editor:NodeArrowCanvas;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
import std;

/*
    NodeArrowCanvas gives the graph and ornament editors the same way to draw connections and
    display their timing. An arrow's label follows both its endpoints and its saved interval, so
    typing a new delay updates the drawing even when neither node moves.
*/

export class NodeArrowCanvas : public KitUI::EditCanvas, public juce::TooltipClient
{
public:

    explicit NodeArrowCanvas(KitUI::CanvasDocument& document);

    void treePropertyChanged(const juce::ValueTree& tree, const juce::Identifier& propertyIdentifier) override;

    juce::String getTooltip() override;

    std::unique_ptr<KitUI::CanvasArrow> makeArrow            (KitUI::CanvasNode* startNode, KitUI::CanvasNode* endNode) override;
    std::unique_ptr<KitUI::CanvasArrow> makeDanglingArrow(KitUI::CanvasNode* startNode, juce::Point<int> tipOffset)     override;
};
