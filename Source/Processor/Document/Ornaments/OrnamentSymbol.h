#pragma once

#include <ArsNovaUI/Theme/Visuals.h>

#include <juce_data_structures/juce_data_structures.h>
#include <juce_graphics/juce_graphics.h>

#include <vector>

/*
    OrnamentSymbol stores the drawing that identifies an ornament on the graph.
    OrnamentSymbolEditor saves strokes as paths and widths relative to a unit square.
    OrnamentSymbol::read reconstructs the strokes so the same drawing can appear at different
    sizes on a node, a library tile or a tool button.
*/

class OrnamentSymbol
{
public:

    static void addStroke(juce::ValueTree ornament, const juce::Path& stroke, float width, juce::UndoManager* undoManager);
    static void erase    (juce::ValueTree ornament, juce::Point<float> centre, float radius, juce::UndoManager* undoManager);

    static std::vector<ArsNovaUI::SymbolStroke> read(const juce::String& symbol);

    static constexpr float defaultStrokeWidth = 0.06f;
};
