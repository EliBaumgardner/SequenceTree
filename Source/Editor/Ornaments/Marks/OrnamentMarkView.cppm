export module SequenceTree.Editor:OrnamentMarkView;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;

/*
    OrnamentMarkView displays the symbol above one decorated note. A missing or unfinished phrase
    gets a warning in the same place so the user can still remove the link from the note.
*/

class OrnamentMarkView : public juce::Component, public juce::SettableTooltipClient
{
public:

    void paint(juce::Graphics& graphics) override;

    KitUI::SymbolMark mark = KitUI::SymbolMark::None;
    juce::String          symbol;
    juce::ValueTree       nodeValueTree;
};
