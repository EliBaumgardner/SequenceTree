#pragma once

#include <ArsNovaUI/Theme/Visuals.h>

#include <juce_data_structures/juce_data_structures.h>
#include <juce_graphics/juce_graphics.h>

#include <vector>

/*
    The drawing of an ornament's symbol, as functions on the ornament's saved tree. A symbol is
    stored as text: a list of strokes, each a path with its width, in a square whose side counts as
    1. Adding a stroke appends it, erasing cuts away every part of a stroke inside a circle,
    splitting strokes where it must, and reading turns the text back into strokes to draw.

    The symbol editor draws and erases through it; the canvas marks, the ornament tiles and the
    bottom bar's ornament button read it.
*/

class OrnamentSymbol
{
public:

    static void addStroke(juce::ValueTree ornament, const juce::Path& stroke, float width, juce::UndoManager* undoManager);
    static void erase    (juce::ValueTree ornament, juce::Point<float> centre, float radius, juce::UndoManager* undoManager);

    static std::vector<ArsNovaUI::SymbolStroke> read(const juce::String& symbol);

    static constexpr float defaultStrokeWidth = 0.06f;
};
