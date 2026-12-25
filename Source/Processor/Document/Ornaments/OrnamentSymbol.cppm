export module SequenceTree.Processor:OrnamentSymbol;

import "JuceKit/JuceProcessor.h";
import JuceKit.Core;
import std;

/*
    OrnamentSymbol stores the pen strokes that identify a phrase above a note. Positions and
    widths are relative to the drawing area, so the symbol keeps its proportions when scaled from
    the drawing window to the graph.
*/

export class OrnamentSymbol
{
public:

    static void addStroke(juce::ValueTree ornament, const juce::Path& stroke, float width, JuceKit::Edit edit);
    static void erase    (juce::ValueTree ornament, juce::Point<float> centre, float radius, JuceKit::Edit edit);

    static std::vector<JuceKit::SymbolStroke> read(const juce::String& symbol);

    static constexpr float defaultStrokeWidth = 0.06f;
};
