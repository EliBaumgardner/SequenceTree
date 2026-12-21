export module SequenceTree.Editor:NodeArrowCanvas;

import "Libraries/JuceInterface.h";
import std;

/*
    NodeArrowCanvas provides the drawing behavior shared by NodeCanvas and OrnamentCanvas. Both
    editors use Arrow for connections. NodeArrowCanvas::treePropertyChanged updates the drawing
    when a musical property such as pitch or duration changes. Each editor chooses the node
    components for its own document.
*/

export class NodeArrowCanvas : public KitUI::EditCanvas, public juce::TooltipClient
{
public:

    explicit NodeArrowCanvas(KitUI::CanvasDocument& document);

    void treePropertyChanged(const juce::ValueTree& tree, const juce::Identifier& propertyIdentifier) override;

    juce::String getTooltip() override;

    std::unique_ptr<KitUI::CanvasArrow> makeArrow            (KitUI::CanvasNode* startNode, KitUI::CanvasNode* endNode) override;
    std::unique_ptr<KitUI::CanvasArrow> makeDanglingArrow(KitUI::CanvasNode* startNode, juce::Point<int> tipOffset) override;
};
