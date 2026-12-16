#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <ArsNovaUI/Theme/Visuals.h>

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
