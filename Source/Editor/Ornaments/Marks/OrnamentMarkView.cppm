export module SequenceTree.Editor:OrnamentMarkView;

import "Libraries/JuceInterface.h";

/*
    OrnamentMarkView draws the symbol above a node that carries an ornament. OrnamentMarks
    positions the symbol and supplies a missing ornament indicator when the figure is unavailable.
    OrnamentApplier handles clicks on the mark.
*/

class OrnamentMarkView : public juce::Component, public juce::SettableTooltipClient
{
public:

    void paint(juce::Graphics& graphics) override;

    ArsNovaUI::SymbolMark mark = ArsNovaUI::SymbolMark::None;
    juce::String          symbol;
    juce::ValueTree       nodeValueTree;
};
