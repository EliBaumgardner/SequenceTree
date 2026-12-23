export module SequenceTree.Editor:OrnamentMarkView;

import "Libraries/JuceInterface.h";

/*
    OrnamentMarkView draws the symbol above a node that carries an ornament. OrnamentMarks
    positions the symbol. When the patch no longer has the ornament, or its figure is incomplete,
    OrnamentMarks has the view draw a sign for a missing ornament instead. A right click on the
    mark opens a menu through OrnamentApplier.
*/

class OrnamentMarkView : public juce::Component, public juce::SettableTooltipClient
{
public:

    void paint(juce::Graphics& graphics) override;

    KitUI::SymbolMark mark = KitUI::SymbolMark::None;
    juce::String          symbol;
    juce::ValueTree       nodeValueTree;
};
