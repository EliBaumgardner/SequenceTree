export module SequenceTree.Editor:NodeArrowCanvas;

import SequenceTree.Interface;
import SequenceTree.Standard;

/*
    NodeArrowCanvas provides the drawing behavior shared by NodeCanvas and OrnamentCanvas. Both
    editors use Arrow for connections. NodeArrowCanvas::treePropertyChanged updates the drawing
    when a musical property such as pitch or duration changes. Each editor chooses the node
    components for its own document.
*/

export class NodeArrowCanvas : public ArsNovaUI::EditCanvas, public juce::TooltipClient
{
public:

    explicit NodeArrowCanvas(ArsNovaUI::CanvasDocument& document);

    void treePropertyChanged(const juce::ValueTree& tree, const juce::Identifier& propertyIdentifier) override;

    juce::String getTooltip() override;

    std::unique_ptr<ArsNovaUI::CanvasArrow> makeArrow        (ArsNovaUI::CanvasNode* startNode, ArsNovaUI::CanvasNode* endNode) override;
    std::unique_ptr<ArsNovaUI::CanvasArrow> makeDanglingArrow(ArsNovaUI::CanvasNode* startNode, juce::Point<int> tipOffset) override;
};
