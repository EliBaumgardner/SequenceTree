module SequenceTree.Editor;

void OrnamentMarkView::paint(juce::Graphics& graphics)
{
    KitUI::CustomLookAndFeel::get(*this).drawSymbolMark(graphics, getLocalBounds().toFloat(), mark, OrnamentSymbol::read(symbol));
}
