#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <ArsNovaUI/Theme/Visuals.h>

/*
    The small mark above a node that carries an ornament: the ornament's symbol, or a marker when
    the ornament no longer exists. OrnamentMarks creates and places one for each ornamented node,
    and a click on it goes to OrnamentApplier.
*/

class OrnamentMarkView : public juce::Component, public juce::SettableTooltipClient
{
public:

    void paint(juce::Graphics& graphics) override;

    ArsNovaUI::SymbolMark mark = ArsNovaUI::SymbolMark::None;
    juce::String          symbol;
    juce::ValueTree       nodeValueTree;
};
