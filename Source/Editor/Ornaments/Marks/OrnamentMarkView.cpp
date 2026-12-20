module SequenceTree.Editor;

import "Libraries/JuceInterface.h";
import SequenceTree.Processor;

void OrnamentMarkView::paint(juce::Graphics& graphics)
{
    ArsNovaUI::CustomLookAndFeel::get(*this).drawSymbolMark(graphics, getLocalBounds().toFloat(), mark, OrnamentSymbol::read(symbol));
}
